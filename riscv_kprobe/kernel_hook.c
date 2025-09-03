
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/kprobes.h>
#include <linux/ioctl.h>
#include <linux/fs.h>
#include <linux/uaccess.h>

// struct pt_regs {
// 	unsigned long epc;
// 	unsigned long ra;
// 	unsigned long sp;
// 	unsigned long gp;
// 	unsigned long tp;
// 	unsigned long t0;
// 	unsigned long t1;
// 	unsigned long t2;
// 	unsigned long s0;
// 	unsigned long s1;
// 	unsigned long a0;
// 	unsigned long a1;
// 	unsigned long a2;
// 	unsigned long a3;
// 	unsigned long a4;
// 	unsigned long a5;
// 	unsigned long a6;
// 	unsigned long a7;
// 	unsigned long s2;
// 	unsigned long s3;
// 	unsigned long s4;
// 	unsigned long s5;
// 	unsigned long s6;
// 	unsigned long s7;
// 	unsigned long s8;
// 	unsigned long s9;
// 	unsigned long s10;
// 	unsigned long s11;
// 	unsigned long t3;
// 	unsigned long t4;
// 	unsigned long t5;
// 	unsigned long t6;
// 	/* Supervisor/Machine CSRs */
// 	unsigned long status;
// 	unsigned long badaddr;
// 	unsigned long cause;
// 	/* a0 value before the syscall */
// 	unsigned long orig_a0;
// };
struct keystone_ioctl_run_enclave {
  uintptr_t eid;
  uintptr_t error;
  uintptr_t value;
};
#define KEYSTONE_IOC_MAGIC 0xa4
#define KEYSTONE_IOC_RUN_ENCLAVE \
  _IOR(KEYSTONE_IOC_MAGIC, 0x04, struct keystone_ioctl_run_enclave)

// pre_handler回调函数，在被探测指令执行前被调用
static int handler_pre(struct kprobe *p, struct pt_regs *regs) {
    // 从寄存器中获取文件名和标志信息
    unsigned long arg0 = regs->a0;
    unsigned long arg1 = regs->a1;
    unsigned long arg2 = regs->a2;
    unsigned long sys_call_id = regs->a7;
    // 打印函数调用信息，包括文件名和标志
    if(arg1 == KEYSTONE_IOC_RUN_ENCLAVE){
        printk(KERN_INFO "sys_ioctl called with a0 =%lx, a1=%lx, a2=%lx, sys_call_id=%lx\n",arg0,arg1,arg2,sys_call_id);
    }
    // 计数器加一
    return 0;
}

// 定义kprobe结构，指定要探测的函数为sys_ioctl，并关联pre_handler回调函数
static struct kprobe kp = {
   .symbol_name = "sys_ioctl",
   .pre_handler = handler_pre,
};

// 模块初始化函数，用于注册kprobe
static int __init mymodule_init(void) {
    int ret;
    // 调用register_kprobe函数注册kprobe
    ret = register_kprobe(&kp);
    if (ret < 0) {
        // 如果注册失败，打印错误信息
        printk(KERN_INFO "register_kprobe_ioctl failed err:%d\n",ret);
        return ret;
    }
    // 如果注册成功，打印成功信息
    printk(KERN_INFO "ioctl_kprobe registered\n");
    return 0;
}

// 模块退出函数，用于卸载kprobe
static void __exit mymodule_exit(void) {
    // 调用unregister_kprobe函数卸载kprobe
    unregister_kprobe(&kp);
    // 打印卸载信息，包括函数被调用的次数
    printk(KERN_INFO "ioctl_kprobe unregistered\n");
}

// 声明模块初始化和退出函数
module_init(mymodule_init);
module_exit(mymodule_exit);
// 指定模块许可证为GPL
MODULE_LICENSE("GPL");