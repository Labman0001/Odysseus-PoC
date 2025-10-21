#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/smp.h>  // 包含 smp_call_function_single 等声明
#include <asm/sbi.h>
//the next define is in keystone_master\sdk\include\shared\sm_call.h
#define SBI_EXT_EXPERIMENTAL_KEYSTONE_ENCLAVE 0x08424b45
#define SBI_SM_RANDOM            3001 //can't use in s-mode?
#define SBI_SM_CREATE_ENCLAVE    2001
#define SBI_SM_DESTROY_ENCLAVE   2002
#define SBI_SM_RUN_ENCLAVE       2003
#define SBI_SM_RESUME_ENCLAVE    2005
#define SBI_SM_TEST              2025
#define SBI_PRINT_PMP            2026
#define FID_RANGE_HOST           2999

static void print_pmp_registers(void *info) {
    struct sbiret sbi_ret;  // SBI调用返回值（包含error和value）
    unsigned int current_hart = smp_processor_id();  // 获取当前执行的hart编号

    // 执行SBI调用：请求SM打印PMP寄存器
    sbi_ret = sbi_ecall(
        SBI_EXT_EXPERIMENTAL_KEYSTONE_ENCLAVE,  // SBI扩展ID
        SBI_PRINT_PMP,                         // 子功能ID
        0, 0, 0, 0, 0, 0                       // 传递给SBI的参数（无）
    );

    // 打印执行结果（包含当前hart编号，验证是否在目标hart上执行）
    if (sbi_ret.error != 0) {
        printk(KERN_ERR "Hart %d: SBI调用失败！错误码=%ld\n",
               current_hart, sbi_ret.error);
    } else {
        printk(KERN_INFO "Hart %d: PMP寄存器读取成功，返回值=0x%lx\n",
               current_hart, sbi_ret.value);
    }
}

static int __init pmp_specific_hart_init(void) {
    int target_hart = 0;  // 目标hart编号（可修改为0、2等在线hart）
    int call_ret;         // smp_call_function_single的返回值

    printk(KERN_INFO "PMP特定hart模块加载成功\n");

    // 检查目标hart是否在线（只有在线的hart才能执行函数）
    if (!cpu_online(target_hart)) {
        printk(KERN_ERR "错误：hart %d未在线，无法执行函数\n", target_hart);
        return -ENODEV;  // 模块加载失败
    }

    // 在指定hart上执行函数，等待执行完成（wait=1）
    call_ret = smp_call_function_single(
        target_hart,         // 目标hart编号
        print_pmp_registers, // 要执行的函数
        NULL,                // 传递给函数的参数（无）
        1                    // 等待函数执行完成
    );

    // 检查smp_call_function_single调用是否成功（如IPI发送失败）
    if (call_ret != 0) {
        printk(KERN_ERR "错误：无法向hart %d发送执行请求，错误码=%d\n",
               target_hart, call_ret);
        return call_ret;  // 模块加载失败
    }

    printk(KERN_INFO "函数已在hart %d上执行完成\n", target_hart);
    return 0;
}

static void __exit pmp_specific_hart_exit(void) {
    printk(KERN_INFO "PMP特定hart模块卸载成功\n");
}

module_init(pmp_specific_hart_init);
module_exit(pmp_specific_hart_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("Execute function on specific RISC-V hart");
MODULE_VERSION("0.1");
    