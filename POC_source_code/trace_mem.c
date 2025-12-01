#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/kprobes.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/string.h>

#define TARGET_IOCTL_CMD 0x8050A400

// 定义 enclave 结构体（与用户空间一致）
struct keystone_ioctl_create_enclave {
    uintptr_t eid;
    uintptr_t min_pages;
    uintptr_t utm_size;
    uintptr_t runtime_paddr;
    uintptr_t user_paddr;
    uintptr_t free_paddr;
    uintptr_t free_requested;
    uintptr_t epm_paddr;
    uintptr_t epm_size;
    uintptr_t utm_paddr;
};

// 保存“调用前”的结构体状态
struct encl_pre_state {
    struct keystone_ioctl_create_enclave data;
    int valid; // 标记是否成功读取
};

// 全局变量：传递用户地址和前状态
static unsigned long target_user_addr;
static struct encl_pre_state target_pre_state;
static DEFINE_SPINLOCK(ioctl_lock);

// 工作队列：处理“调用后”的读取和对比
struct ioctl_work_data {
    struct work_struct work;
    unsigned long user_addr;
    struct encl_pre_state pre_state; // 复制“调用前”的状态
};

static struct workqueue_struct *ioctl_kprobe_wq;

// 对比前后结构体，打印修改的字段
static void compare_encl_states(const struct keystone_ioctl_create_enclave *pre,
                               const struct keystone_ioctl_create_enclave *post) {
    printk(KERN_INFO "=== Enclave Struct Modifications ===\n");
    
    #define CHECK_FIELD(field) \
            printk(KERN_INFO "  %-16s: 0x%lx → 0x%lx\n", #field, pre->field, post->field); 
                
    CHECK_FIELD(eid);
    CHECK_FIELD(min_pages);
    CHECK_FIELD(utm_size);
    CHECK_FIELD(runtime_paddr);
    CHECK_FIELD(user_paddr);
    CHECK_FIELD(free_paddr);
    CHECK_FIELD(free_requested);
    CHECK_FIELD(epm_paddr); // 内核分配的 EPM 物理地址
    CHECK_FIELD(epm_size);  // 内核分配的 EPM 大小
    CHECK_FIELD(utm_paddr); // 内核分配的 UTM 物理地址
    
    #undef CHECK_FIELD
    printk(KERN_INFO "=====================================\n");
}

// 工作队列处理函数：读取“调用后”状态并对比
static void ioctl_process_modifications(struct work_struct *work) {
    struct ioctl_work_data *data = container_of(work, struct ioctl_work_data, work);
    struct keystone_ioctl_create_enclave post_data;
    int ret;

    // 读取“调用后”的用户结构体（进程上下文，安全）
    ret = copy_from_user(&post_data, (void __user *)data->user_addr, sizeof(post_data));
    if (ret != 0) {
        printk(KERN_WARNING "WORKQUEUE: Failed to read post-ioctl encl data (ret=%d)\n", ret);
        goto out;
    }

    // 对比前后状态（仅当“调用前”状态有效时）
    if (data->pre_state.valid) {
        compare_encl_states(&data->pre_state.data, &post_data);
    } else {
        printk(KERN_WARNING "WORKQUEUE: Pre-ioctl state is invalid, skip comparison\n");
    }

out:
    // 释放内存
    kfree(data);
}

// pre_handler：调用前读取结构体初始状态
static int handler_pre(struct kprobe *p, struct pt_regs *regs) {
    unsigned long ioctl_cmd = regs->a1;
    unsigned long user_addr = regs->a2;
    struct encl_pre_state pre_state = {.valid = 0};
    unsigned long flags;
    int ret;

    // 仅处理目标 ioctl
    if (ioctl_cmd != TARGET_IOCTL_CMD)
        return 0;

    printk(KERN_INFO "KPROBE: Detected target ioctl (cmd=0x%lx), user_addr=0x%lx\n",
           ioctl_cmd, user_addr);

    // 原子上下文安全读取“调用前”的结构体
    ret = __copy_from_user_inatomic(&pre_state.data, (void __user *)user_addr, sizeof(pre_state.data));
    if (ret == 0) {
        pre_state.valid = 1;
        printk(KERN_INFO "KPROBE: Successfully read pre-ioctl encl state\n");
    } else {
        printk(KERN_WARNING "KPROBE: Failed to read pre-ioctl encl data (ret=%d)\n", ret);
    }

    // 自旋锁保护：更新全局变量（传递给 post_handler）
    spin_lock_irqsave(&ioctl_lock, flags);
    {
        target_user_addr = user_addr;
        target_pre_state = pre_state; // 复制前状态
    }
    spin_unlock_irqrestore(&ioctl_lock, flags);

    return 0;
}

// post_handler：提交工作队列，处理“调用后”状态
static void handler_post(struct kprobe *p, struct pt_regs *regs, unsigned long flags) {
    struct ioctl_work_data *work_data;
    unsigned long user_addr;
    struct encl_pre_state pre_state;

    // 自旋锁保护：读取全局变量（避免并发冲突）
    spin_lock_irqsave(&ioctl_lock, flags);
    {
        user_addr = target_user_addr;
        pre_state = target_pre_state;
        // 重置全局变量，避免影响下一次调用
        target_user_addr = 0;
        memset(&target_pre_state, 0, sizeof(target_pre_state));
    }
    spin_unlock_irqrestore(&ioctl_lock, flags);

    // 仅当用户地址有效时，提交工作队列
    if (user_addr == 0)
        return;

    // 分配工作数据内存（原子上下文用 GFP_ATOMIC）
    work_data = kmalloc(sizeof(*work_data), GFP_ATOMIC);
    if (!work_data) {
        printk(KERN_ERR "KPROBE: Failed to allocate work data\n");
        return;
    }

    // 初始化工作项，传递数据
    INIT_WORK(&work_data->work, ioctl_process_modifications);
    work_data->user_addr = user_addr;
    work_data->pre_state = pre_state; // 传递“调用前”状态

    // 提交工作到队列（原子上下文安全）
    queue_work(ioctl_kprobe_wq, &work_data->work);
}

// 定义 kprobe
static struct kprobe kp = {
    .symbol_name = "sys_ioctl",
    .pre_handler = handler_pre,
    .post_handler = handler_post,
};

// 模块初始化
static int __init mymodule_init(void) {
    int ret;

    // 创建工作队列
    ioctl_kprobe_wq = create_workqueue("keystone_encl_wq");
    if (!ioctl_kprobe_wq) {
        printk(KERN_ERR "Failed to create workqueue\n");
        return -ENOMEM;
    }

    // 注册 kprobe
    ret = register_kprobe(&kp);
    if (ret < 0) {
        printk(KERN_INFO "register_kprobe failed (err=%d)\n", ret);
        destroy_workqueue(ioctl_kprobe_wq);
        return ret;
    }

    printk(KERN_INFO "Enclave modification tracker module loaded\n");
    return 0;
}

// 模块退出
static void __exit mymodule_exit(void) {
    unregister_kprobe(&kp);
    destroy_workqueue(ioctl_kprobe_wq); // 等待所有工作完成
    printk(KERN_INFO "Enclave modification tracker module unloaded\n");
}

module_init(mymodule_init);
module_exit(mymodule_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Track keystone ioctl modifications to encl struct");