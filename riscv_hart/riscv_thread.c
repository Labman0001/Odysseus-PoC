
#include <linux/module.h>
#include <linux/sched/rt.h>
#include <linux/sched.h>
#include <linux/sched/types.h>
#include <linux/delay.h> 
#include <linux/kthread.h>
#include <linux/cpumask.h>

static struct task_struct *thread;
static int cpu_id = 3;  // 绑定到CPU1

int thread_func(void *data) {
    preempt_disable();
    while (!kthread_should_stop()) {
        printk("Running on CPU%d\n", smp_processor_id());
        udelay(1000);
    }
    preempt_enable();
    return 0;
}

static int __init mod_init(void) {
    // 创建线程
    thread = kthread_create(thread_func, NULL, "kthread_bound");
    if (IS_ERR(thread)) return PTR_ERR(thread);

    // 绑定CPU
    set_cpus_allowed_ptr(thread, cpumask_of(cpu_id));
    // struct sched_param param;
    // param.sched_priority = 99;
    // sched_set_fifo(99);
    wake_up_process(thread);
    return 0;
}

static void __exit mod_exit(void) {
    if (thread) kthread_stop(thread);
    printk("Kernel thread is exited....\n");
}

module_init(mod_init);
module_exit(mod_exit);
MODULE_LICENSE("GPL");
