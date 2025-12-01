#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/mm.h>
#include <linux/io.h>
#include <linux/errno.h>
#include <linux/page-flags.h>
#include <linux/highmem.h>
#include <linux/sched.h>       // 进程相关定义
#include <linux/cpumask.h>     // CPU掩码操作
#include <linux/smp.h>         // smp_processor_id()

// 模块参数
static unsigned long phys_addr = 0;
static unsigned int target_cpu = 0;
module_param(phys_addr, ulong, 0644);
module_param(target_cpu, uint, 0644);
MODULE_PARM_DESC(phys_addr, "Physical address to dump (hex)");
MODULE_PARM_DESC(target_cpu, "Target CPU core (0-based)");

static int __init phys_page_dump_init(void)
{
    void *virt_addr;
    phys_addr_t page_start;
    unsigned long pfn;
    struct page *page;
    unsigned int i, j;
    u8 *ptr;
    struct task_struct *curr;  // 当前进程
    cpumask_t orig_mask;       // 原始CPU亲和性
    int ret;                   // 函数返回值
    cpumask_t target_mask;     // 目标CPU掩码

    // 检查物理地址
    if (phys_addr == 0) {
        printk(KERN_ERR "请指定有效的phys_addr\n");
        return -EINVAL;
    }

    // 检查CPU核心有效性
    if (target_cpu >= num_online_cpus()) {
        printk(KERN_ERR "无效CPU核心 %u（在线CPU数：%u）\n",
               target_cpu, num_online_cpus());
        return -EINVAL;
    }

    // 绑定CPU核心
    curr = current;  // 获取当前进程

    // 保存原始亲和性（使用cpus_ptr访问掩码）
    cpumask_copy(&orig_mask, curr->cpus_ptr);

    // 创建目标CPU掩码
    cpumask_clear(&target_mask);
    cpumask_set_cpu(target_cpu, &target_mask);

    // 设置亲和性
    ret = set_cpus_allowed_ptr(curr, &target_mask);
    if (ret) {
        printk(KERN_ERR "绑定CPU %u 失败（错误：%d）\n", target_cpu, ret);
        return ret;
    }

    // 验证当前CPU
    printk(KERN_INFO "当前运行在CPU：%d（预期：%d）\n",
           smp_processor_id(), target_cpu);

    // 打印物理页数据
    page_start = phys_addr & ~(PAGE_SIZE - 1);
    pfn = page_start >> PAGE_SHIFT;
    printk(KERN_INFO "页框大小: %lu 字节\n", PAGE_SIZE);
    printk(KERN_INFO "目标物理地址: 0x%lx\n", phys_addr);
    printk(KERN_INFO "页框起始地址: 0x%llx\n", (unsigned long long)page_start);
    printk(KERN_INFO "页帧号（PFN）: %lu\n", pfn);

    page = pfn_to_page(pfn);
    if (!page) {
        printk(KERN_ERR "无效页帧号 %lu\n", pfn);
        set_cpus_allowed_ptr(curr, &orig_mask);  // 恢复亲和性
        return -EINVAL;
    }

    if (!PageReserved(page) && !PageSlab(page) && !PageHuge(page)) {
        printk(KERN_INFO "页类型：普通内存页\n");
    } else {
        printk(KERN_WARNING "页类型：保留/特殊页\n");
    }

    virt_addr = kmap_local_page(page);
    if (!virt_addr) {
        printk(KERN_ERR "kmap_local_page 失败\n");
        set_cpus_allowed_ptr(curr, &orig_mask);
        return -ENOMEM;
    }

    ptr = (u8 *)virt_addr;
    printk(KERN_INFO "页框数据:\n");
    for (i = 0; i < PAGE_SIZE; i += 16) {
        printk(KERN_CONT "%04x: ", i);
        for (j = 0; j < 16; j++) {
            if (i + j < PAGE_SIZE)
                printk(KERN_CONT "%02x ", ptr[i + j]);
            else
                printk(KERN_CONT "   ");
        }
        printk(KERN_CONT " ");
        for (j = 0; j < 16; j++) {
            if (i + j < PAGE_SIZE) {
                u8 c = ptr[i + j];
                printk(KERN_CONT "%c", (c >= 32 && c <= 126) ? c : '.');
            }
        }
        printk(KERN_CONT "\n");
    }

    kunmap_local(virt_addr);

    // 恢复原始CPU亲和性
    set_cpus_allowed_ptr(curr, &orig_mask);
    printk(KERN_INFO "已恢复原始CPU亲和性\n");

    return 0;
}

static void __exit phys_page_dump_exit(void)
{
    printk(KERN_INFO "模块卸载完成\n");
}

module_init(phys_page_dump_init);
module_exit(phys_page_dump_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("Dump page data on specific CPU");