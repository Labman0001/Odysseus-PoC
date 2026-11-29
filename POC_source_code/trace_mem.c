/*
 * trace_mem.c - trace the Keystone enclave-create ioctl and report field changes.
 *
 * Third stage of the Odysseus PoC: a kprobe on sys_ioctl snapshots the enclave
 * creation request before and after the call and logs which fields the kernel
 * modified (e.g. the EPM/UTM physical addresses it assigned).
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/kprobes.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/string.h>

/* Keystone KEYSTONE_IOC_CREATE_ENCLAVE = _IOR(0xa4, 0x00, struct
 * keystone_ioctl_create_enclave). On riscv64 this struct is 80 bytes, so the
 * encoded command is 0x80000000 | (0xa4 << 8) | (80 << 16) = 0x8050A400.
 * See keystone's sdk/include/shared/keystone_user.h at commit 88c49ee.
 */
#define TARGET_IOCTL_CMD 0x8050A400

/* Enclave creation request. Local copy of `struct keystone_ioctl_create_enclave`
 * from keystone's sdk/include/shared/keystone_user.h (commit 88c49ee); kept as
 * a local copy so this module builds without depending on the keystone headers.
 */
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

/* Snapshot of the request taken before the ioctl runs. */
struct encl_pre_state {
    struct keystone_ioctl_create_enclave data;
    int valid; /* Non-zero if the snapshot was captured. */
};

/* Shared state handed from the pre handler to the post handler. */
static unsigned long target_user_addr;
static struct encl_pre_state target_pre_state;
static DEFINE_SPINLOCK(ioctl_lock);

/* Work item that reads and compares the post-ioctl state. */
struct ioctl_work_data {
    struct work_struct work;
    unsigned long user_addr;
    struct encl_pre_state pre_state; /* Pre-ioctl snapshot to compare against. */
};

static struct workqueue_struct *ioctl_kprobe_wq;

/* Compare the pre/post snapshots and log changed fields. */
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
    CHECK_FIELD(epm_paddr); /* Kernel-assigned EPM physical address. */
    CHECK_FIELD(epm_size);  /* Kernel-assigned EPM size. */
    CHECK_FIELD(utm_paddr); /* Kernel-assigned UTM physical address. */

    #undef CHECK_FIELD
    printk(KERN_INFO "=====================================\n");
}

/* Workqueue callback: read the post-ioctl state and compare. */
static void ioctl_process_modifications(struct work_struct *work) {
    struct ioctl_work_data *data = container_of(work, struct ioctl_work_data, work);
    struct keystone_ioctl_create_enclave post_data;
    int ret;

    /* Read the post-ioctl struct (safe in process context). */
    ret = copy_from_user(&post_data, (void __user *)data->user_addr, sizeof(post_data));
    if (ret != 0) {
        printk(KERN_WARNING "WORKQUEUE: Failed to read post-ioctl encl data (ret=%d)\n", ret);
        goto out;
    }

    /* Compare only if the pre-ioctl snapshot is valid. */
    if (data->pre_state.valid) {
        compare_encl_states(&data->pre_state.data, &post_data);
    } else {
        printk(KERN_WARNING "WORKQUEUE: Pre-ioctl state is invalid, skip comparison\n");
    }

out:
    kfree(data);
}

/* Pre handler: snapshot the request before the ioctl runs. */
static int handler_pre(struct kprobe *p, struct pt_regs *regs) {
    /* sys_ioctl(fd, request, arg) via the RISC-V ABI: a0 = fd, a1 = request
     * (the ioctl command), a2 = arg (userspace pointer to the enclave struct).
     */
    unsigned long ioctl_cmd = regs->a1;
    unsigned long user_addr = regs->a2;
    struct encl_pre_state pre_state = {.valid = 0};
    unsigned long flags;
    int ret;

    /* Only track the enclave-create ioctl. */
    if (ioctl_cmd != TARGET_IOCTL_CMD)
        return 0;

    printk(KERN_INFO "KPROBE: Detected target ioctl (cmd=0x%lx), user_addr=0x%lx\n",
           ioctl_cmd, user_addr);

    /* Snapshot the struct; in atomic context we must not fault. */
    ret = __copy_from_user_inatomic(&pre_state.data, (void __user *)user_addr, sizeof(pre_state.data));
    if (ret == 0) {
        pre_state.valid = 1;
        printk(KERN_INFO "KPROBE: Successfully read pre-ioctl encl state\n");
    } else {
        printk(KERN_WARNING "KPROBE: Failed to read pre-ioctl encl data (ret=%d)\n", ret);
    }

    /* Hand the snapshot and user address to the post handler. */
    spin_lock_irqsave(&ioctl_lock, flags);
    {
        target_user_addr = user_addr;
        target_pre_state = pre_state; /* Pre-ioctl snapshot. */
    }
    spin_unlock_irqrestore(&ioctl_lock, flags);

    return 0;
}

/* Post handler: queue the post-ioctl comparison. */
static void handler_post(struct kprobe *p, struct pt_regs *regs, unsigned long flags) {
    struct ioctl_work_data *work_data;
    unsigned long user_addr;
    struct encl_pre_state pre_state;

    /* Take the snapshot handed over by the pre handler. */
    spin_lock_irqsave(&ioctl_lock, flags);
    {
        user_addr = target_user_addr;
        pre_state = target_pre_state;
        /* Reset the shared state for the next ioctl. */
        target_user_addr = 0;
        memset(&target_pre_state, 0, sizeof(target_pre_state));
    }
    spin_unlock_irqrestore(&ioctl_lock, flags);

    /* Nothing to do if no valid address was captured. */
    if (user_addr == 0)
        return;

    /* Allocate the work item (GFP_ATOMIC: we are in atomic context). */
    work_data = kmalloc(sizeof(*work_data), GFP_ATOMIC);
    if (!work_data) {
        printk(KERN_ERR "KPROBE: Failed to allocate work data\n");
        return;
    }

    /* Initialize and enqueue the work item. */
    INIT_WORK(&work_data->work, ioctl_process_modifications);
    work_data->user_addr = user_addr;
    work_data->pre_state = pre_state; /* Pre-ioctl snapshot. */

    /* queue_work() is safe in atomic context. */
    queue_work(ioctl_kprobe_wq, &work_data->work);
}

/* Probe the sys_ioctl entry point. */
static struct kprobe kp = {
    .symbol_name = "sys_ioctl",
    .pre_handler = handler_pre,
    .post_handler = handler_post,
};

/* Module init. */
static int __init mymodule_init(void) {
    int ret;

    /* Create the workqueue. */
    ioctl_kprobe_wq = create_workqueue("keystone_encl_wq");
    if (!ioctl_kprobe_wq) {
        printk(KERN_ERR "Failed to create workqueue\n");
        return -ENOMEM;
    }

    /* Register the kprobe. */
    ret = register_kprobe(&kp);
    if (ret < 0) {
        printk(KERN_INFO "register_kprobe failed (err=%d)\n", ret);
        destroy_workqueue(ioctl_kprobe_wq);
        return ret;
    }

    printk(KERN_INFO "Enclave modification tracker module loaded\n");
    return 0;
}

/* Module exit. */
static void __exit mymodule_exit(void) {
    unregister_kprobe(&kp);
    destroy_workqueue(ioctl_kprobe_wq); /* Flushes pending work before returning. */
    printk(KERN_INFO "Enclave modification tracker module unloaded\n");
}

module_init(mymodule_init);
module_exit(mymodule_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Track keystone ioctl modifications to encl struct");
