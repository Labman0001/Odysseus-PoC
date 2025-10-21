
#include <linux/module.h>
#include <linux/kernel.h>
#include <asm/sbi.h>
#define SBI_EXT_HSM 0x48534D
#define SBI_HSM_HART_INTERRUPTIBLE_MASK 6
static int __init hart_interruptible_init(void)
{
    struct sbiret ret;
    unsigned long mask;
    int i;

    // 调用SBI_HSM_HART_INTERRUPTIBLE_MASK
    ret = sbi_ecall(SBI_EXT_HSM, SBI_HSM_HART_INTERRUPTIBLE_MASK,
                    0, 0, 0, 0, 0, 0);

    if (ret.error) {
        pr_err("SBI call failed with error: %ld\n", ret.error);
        return -EIO;
    }

    mask = ret.value;
    pr_info("Interruptible hart mask: 0x%lx\n", mask);

    // 解析每个hart状态
    pr_info("Interruptible harts:");
    for (i = 0; i < sizeof(mask) * 8; i++) {
        if (mask & (1UL << i))
            pr_cont(" %d", i);
    }
    pr_cont("\n");

    return 0;
}

static void __exit hart_interruptible_exit(void)
{
    pr_info("Module unloaded\n");
}

module_init(hart_interruptible_init);
module_exit(hart_interruptible_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Query RISC-V interruptible harts status");
