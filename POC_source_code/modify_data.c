#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/mm.h>
#include <linux/io.h>
#include <linux/errno.h>
#include <linux/page-flags.h>
#include <linux/highmem.h>
#include <linux/sched.h>
#include <linux/cpumask.h>
#include <linux/smp.h>
#include <linux/minmax.h>  // 用于min函数
#include <linux/string.h>   // 字符串操作

// 模块参数定义
static unsigned long phys_addr = 0;        // 起始物理地址
static unsigned int target_cpu = 0;        // 目标CPU核心
static unsigned long mem_size = 0;         // 要访问的连续物理内存大小(字节)
static char *target_string = NULL;         // 要查找的目标字符串
static char *new_string = NULL;            // 要替换的新字符串

module_param(phys_addr, ulong, 0644);
module_param(target_cpu, uint, 0644);
module_param(mem_size, ulong, 0644);
module_param(target_string, charp, 0644);
module_param(new_string, charp, 0644);

MODULE_PARM_DESC(phys_addr, "Start physical address (hex) to access");
MODULE_PARM_DESC(target_cpu, "Target CPU core (0-based) to run on");
MODULE_PARM_DESC(mem_size, "Size of continuous physical memory to access (bytes)");
MODULE_PARM_DESC(target_string, "Target string to search in physical memory");
MODULE_PARM_DESC(new_string, "New string to replace target string (NULL = fill 0)");

static int __init phys_mem_replace_init(void)
{
    struct task_struct *curr;
    cpumask_t orig_mask, target_mask;
    int ret;
    phys_addr_t end_phys;                  // 物理内存结束地址
    unsigned long start_pfn, end_pfn;      // 起始/结束页帧号
    size_t target_len, new_len;            // 查找/替换字符串长度
    unsigned int search_count = 0;         // 找到目标字符串次数
    unsigned int replace_count = 0;        // 成功替换次数

    // ========== 参数合法性检查 ==========
    if (phys_addr == 0) {
        printk(KERN_ERR "phys_addr must be non-zero!\n");
        return -EINVAL;
    }

    if (mem_size == 0) {
        printk(KERN_ERR "mem_size must be greater than 0!\n");
        return -EINVAL;
    }

    if (!target_string || strlen(target_string) == 0) {
        printk(KERN_ERR "target_string must be non-empty!\n");
        return -EINVAL;
    }

    if (target_cpu >= num_online_cpus()) {
        printk(KERN_ERR "Invalid target CPU %u (online CPUs: %u)\n",
               target_cpu, num_online_cpus());
        return -EINVAL;
    }

    // 计算结束物理地址，检查溢出
    end_phys = phys_addr + mem_size - 1;
    if (end_phys < phys_addr) {
        printk(KERN_ERR "mem_size too large, physical address overflow!\n");
        return -EINVAL;
    }

    // 计算字符串长度
    target_len = strlen(target_string);
    new_len = new_string ? strlen(new_string) : 0;

    // 打印基本信息
    printk(KERN_INFO "=====================================\n");
    printk(KERN_INFO "Physical Memory Search & Replace Start\n");
    printk(KERN_INFO "Start physical addr: 0x%lx\n", phys_addr);
    printk(KERN_INFO "End physical addr:   0x%llx\n", (unsigned long long)end_phys);
    printk(KERN_INFO "Memory size:         %lu bytes\n", mem_size);
    printk(KERN_INFO "Target string:       '%s' (length: %zu)\n", target_string, target_len);
    printk(KERN_INFO "New string:          '%s' (length: %zu)\n", 
           new_string ? new_string : "NULL", new_len);
    printk(KERN_INFO "Target CPU:          %u\n", target_cpu);
    printk(KERN_INFO "=====================================\n");

    // ========== 绑定到目标CPU ==========
    curr = current;
    cpumask_copy(&orig_mask, curr->cpus_ptr);
    cpumask_clear(&target_mask);
    cpumask_set_cpu(target_cpu, &target_mask);

    ret = set_cpus_allowed_ptr(curr, &target_mask);
    if (ret) {
        printk(KERN_ERR "Failed to bind to CPU %u (err: %d)\n", target_cpu, ret);
        return ret;
    }

    // 验证当前CPU
    printk(KERN_INFO "Running on CPU: %d (expected: %d)\n\n",
           smp_processor_id(), target_cpu);

    // ========== 计算页范围 ==========
    start_pfn = phys_addr >> PAGE_SHIFT;
    end_pfn = end_phys >> PAGE_SHIFT;

    // ========== 遍历所有页 ==========
    for (unsigned long pfn = start_pfn; pfn <= end_pfn; pfn++) {
        struct page *page;
        void *virt_addr;
        u8 *page_ptr;
        phys_addr_t page_phys = (phys_addr_t)pfn << PAGE_SHIFT;
        phys_addr_t page_start = page_phys;
        phys_addr_t page_end = page_phys + PAGE_SIZE - 1;
        
        // 计算当前页在有效内存范围内的起始/结束地址
        phys_addr_t range_start = max(page_start, (phys_addr_t)phys_addr);
        phys_addr_t range_end = min(page_end, end_phys);
        off_t page_off = range_start - page_start;  // 页内有效起始偏移
        size_t valid_len = range_end - range_start + 1;  // 页内有效长度

        printk(KERN_INFO "---------------- PFN: %lu ----------------\n", pfn);
        printk(KERN_INFO "Page phys range: 0x%llx - 0x%llx\n",
               (unsigned long long)page_start, (unsigned long long)page_end);
        printk(KERN_INFO "Valid range:     0x%llx - 0x%llx (offset: %lld, len: %zu)\n",
               (unsigned long long)range_start, (unsigned long long)range_end,
               (long long)page_off, valid_len);

        // 跳过无效页
        page = pfn_to_page(pfn);
        if (!page) {
            printk(KERN_ERR "PFN %lu: Invalid page!\n", pfn);
            continue;
        }

        // 跳过保留/特殊页（防止内核崩溃）
        if (PageReserved(page) || PageSlab(page) || PageHuge(page)) {
            printk(KERN_WARNING "PFN %lu: Reserved/special page, skip!\n", pfn);
            continue;
        }

        // 映射物理页到内核虚拟地址
        virt_addr = kmap_local_page(page);
        if (!virt_addr) {
            printk(KERN_ERR "PFN %lu: kmap_local_page failed!\n", pfn);
            continue;
        }
        page_ptr = (u8 *)virt_addr + page_off;

        // ========== 在页内有效范围查找字符串 ==========
        if (valid_len < target_len) {
            printk(KERN_INFO "PFN %lu: Valid len (%zu) < target len (%zu), skip search\n",
                   pfn, valid_len, target_len);
            kunmap_local(virt_addr);
            continue;
        }

        // 遍历所有可能的起始位置
        for (off_t i = 0; i <= valid_len - target_len; i++) {
            // 匹配目标字符串
            if (memcmp(page_ptr + i, target_string, target_len) == 0) {
                search_count++;
                printk(KERN_INFO "PFN %lu: Found target string at offset %lld (phys: 0x%llx)\n",
                       pfn, (long long)(page_off + i),
                       (unsigned long long)(range_start + i));

                // ========== 执行替换逻辑 ==========
                // 1. 复制新字符串（最多target_len个字节）
                size_t copy_len = min(new_len, target_len);
                if (new_string && copy_len > 0) {
                    memcpy(page_ptr + i, new_string, copy_len);
                }

                // 2. 剩余部分填0（如果target_len > new_len）
                if (target_len > new_len) {
                    memset(page_ptr + i + new_len, 0, target_len - new_len);
                }

                replace_count++;
                printk(KERN_INFO "PFN %lu: Replaced successfully (copy: %zu bytes, fill 0: %zu bytes)\n",
                       pfn, copy_len, (target_len > new_len) ? (target_len - new_len) : 0);
            }
        }

        // 解除页映射
        kunmap_local(virt_addr);
    }

    // ========== 恢复CPU亲和性 ==========
    set_cpus_allowed_ptr(curr, &orig_mask);

    // ========== 打印汇总信息 ==========
    printk(KERN_INFO "\n=====================================\n");
    printk(KERN_INFO "Search & Replace Summary\n");
    printk(KERN_INFO "Total found target string: %u times\n", search_count);
    printk(KERN_INFO "Total replaced successfully: %u times\n", replace_count);
    printk(KERN_INFO "CPU affinity restored\n");
    printk(KERN_INFO "=====================================\n");

    return 0;
}

static void __exit phys_mem_replace_exit(void)
{
    printk(KERN_INFO "Physical memory replace module unloaded\n");
}

module_init(phys_mem_replace_init);
module_exit(phys_mem_replace_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Custom Modification");
MODULE_DESCRIPTION("Search and replace string in specified continuous physical memory on target CPU");