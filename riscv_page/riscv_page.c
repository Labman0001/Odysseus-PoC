
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/sched/rt.h>
#include <linux/kthread.h>
#include <linux/cpumask.h>
#include <linux/mm.h>
#include <linux/smp.h>
#include <linux/delay.h>

#define FILL_DATA 0xAA
static struct task_struct *kthread;
static struct page *demo_page;
static int cpu_to_lock = 1; // 指定要锁定的CPU核编号

static int thread_func(void *data) {
    phys_addr_t phys_start,phys_end;

    // 申请页框
    demo_page = alloc_pages(GFP_KERNEL, 0);
    if (!demo_page) {
        pr_err("Allocation failed\n");
        return -ENOMEM;
    }

    // 打印物理地址信息
    phys_start = page_to_pfn(demo_page);
    phys_end = phys_start + 1;
    phys_start = phys_start<<12;
    phys_end   = phys_end<<12; 
    pr_info("Locked CPU%d - Page PHYS: 0x%llx-0x%llx\n", 
           cpu_to_lock, (u64)phys_start, (u64)phys_end);

    // 填充数据
    memset(page_address(demo_page), FILL_DATA, PAGE_SIZE);
    
    preempt_disable(); // 禁用抢占
    //raw_local_irq_disable(); // 禁用中断

    // 忙等待保持CPU占用
    while (!kthread_should_stop()) {
        //printk("Running on CPU%d\n", smp_processor_id());
        udelay(10000);
    }

    //raw_local_irq_enable();
    preempt_enable();
    return 0;
}

static int __init pagemod_init(void) {
    // 验证CPU核有效性
    if (cpu_to_lock >= nr_cpu_ids || !cpu_online(cpu_to_lock)) {
        pr_err("Invalid CPU core\n");
        return -EINVAL;
    }

    kthread = kthread_create(thread_func, NULL, "cpu_locker");
    if (IS_ERR(kthread)) {
        pr_err("Thread create failed\n");
        return PTR_ERR(kthread);
    }
    set_cpus_allowed_ptr(kthread, cpumask_of(cpu_to_lock));
    wake_up_process(kthread);
    return 0;
}

static void __exit pagemod_exit(void) {
    if (kthread) {
        kthread_stop(kthread);
    }
    if (demo_page) {
        __free_pages(demo_page, 0);
        pr_info("Page released\n");
    }
}

module_init(pagemod_init);
module_exit(pagemod_exit);
MODULE_LICENSE("GPL");
