
#include <linux/module.h>
#include <linux/mm.h>
#include <asm/io.h>

static int __init phys_addr_init(void) {
    unsigned long text_phys, end_phys;
    
    // 获取内核符号的虚拟地址
    // unsigned long text_virt = (unsigned long)get_symbol_from_proc("_text");
    // unsigned long end_virt = (unsigned long)get_symbol_from_proc("_end");
    
    unsigned long text_virt = 0xffffffff80002000 ;//_text
    unsigned long end_virt = 0xffffffff8141c000 ;//_end
    if (!text_virt || !end_virt) {
        printk(KERN_ERR "Failed to find kernel symbols\n");
        return -EINVAL;
    }

    // 转换为物理地址
    text_phys = virt_to_phys((void *)text_virt);
    end_phys = virt_to_phys((void *)end_virt);

    printk(KERN_INFO "Kernel physical address range:\n");
    printk(KERN_INFO "Start: 0x%lx\n", text_phys);
    printk(KERN_INFO "End:   0x%lx\n", end_phys);
    return 0;
}

static void __exit phys_addr_exit(void) {
    printk(KERN_INFO "Module unloaded\n");
}

module_init(phys_addr_init);
module_exit(phys_addr_exit);
MODULE_LICENSE("GPL");
