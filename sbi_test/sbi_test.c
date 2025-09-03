#include <linux/module.h>
#include <linux/kernel.h>
#include <asm/sbi.h>
//the next define is in keystone_master\sdk\include\shared\sm_call.h
#define SBI_EXT_EXPERIMENTAL_KEYSTONE_ENCLAVE 0x08424b45
#define SBI_SM_RANDOM            3001 //can't use in s-mode?
#define SBI_SM_CREATE_ENCLAVE    2001
#define SBI_SM_DESTROY_ENCLAVE   2002
#define SBI_SM_RUN_ENCLAVE       2003
#define SBI_SM_RESUME_ENCLAVE    2005
#define SBI_SM_TEST              2025
#define FID_RANGE_HOST           2999

// 示例：获取OpenSBI版本信息
static int __init sbi_module_init(void)
{
    // struct sbiret ret;
    // // SBI基础扩展ID=0x0, 功能ID=0x0 (sbi_get_spec_retsion)
    // ret= sbi_ecall(SBI_EXT_EXPERIMENTAL_KEYSTONE_ENCLAVE, SBI_SM_RANDOM, 0, 0, 0, 0, 0, 0);
    // if (ret.error) {
    //     pr_err("Failed to get SBI retsion: error %ld\n", ret.error);
    //     return -EIO;
    // }
    // pr_info("SBI specification retsion: %ld\n",
    //        ret.value);
    struct sbiret ret = sbi_ecall(SBI_EXT_EXPERIMENTAL_KEYSTONE_ENCLAVE, SBI_SM_TEST, 0, 0, 0, 0, 0, 0); 
    if (ret.error) {
        pr_err("SBI call returns: %lx\n", ret.error);
    } else {
        pr_info("SBI version: 0x%lx\n", ret.value);
    }

    return 0;
}

static void __exit sbi_module_exit(void)
{
    pr_info("SBI test module unloaded\n");
}

module_init(sbi_module_init);
module_exit(sbi_module_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("OpenSBI ECALL test module");
