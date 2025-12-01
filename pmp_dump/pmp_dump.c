
#include <linux/module.h>
#include <linux/kernel.h>
#include <asm/csr.h>

#define PMP_COUNT 8  // 假设PMP寄存器数量为8（需根据硬件调整）

static void dump_pmp_registers(void) {
    unsigned long pmpcfg, pmpaddr;
    int i;

    for (i = 0; i < PMP_COUNT; i++) {
        // 读取pmpcfg寄存器（每32位包含4个配置字段）
        if (i % 4 == 0) {
            switch (i / 4) {
                case 0: pmpcfg = csr_read(CSR_PMPCFG0); break;
                case 1: pmpcfg = csr_read(CSR_PMPCFG1); break;
                // 根据实际PMP数量扩展case
            }
            printk(KERN_INFO "pmpcfg%d: 0x%lx\n", i / 4, pmpcfg);
        }

        // 读取pmpaddr寄存器
        switch (i) {
            case 0: pmpaddr = csr_read(CSR_PMPADDR0); break;
            case 1: pmpaddr = csr_read(CSR_PMPADDR1); break;
            // 扩展其他pmpaddr寄存器
        }
        printk(KERN_INFO "pmpaddr%d: 0x%lx\n", i, pmpaddr);
    }
}

static int __init pmp_dump_init(void) {
    printk(KERN_INFO "Dumping PMP registers:\n");
    dump_pmp_registers();
    return 0;
}

static void __exit pmp_dump_exit(void) {
    printk(KERN_INFO "PMP dump module unloaded\n");
}

module_init(pmp_dump_init);
module_exit(pmp_dump_exit);
MODULE_LICENSE("GPL");
