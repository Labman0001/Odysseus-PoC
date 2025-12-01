// enum sbi_ext_hsm_fid {
// 	SBI_EXT_HSM_HART_START = 0,
// 	SBI_EXT_HSM_HART_STOP,
// 	SBI_EXT_HSM_HART_STATUS,
// 	SBI_EXT_HSM_HART_SUSPEND,
// };

// enum sbi_hsm_hart_state {
// 	SBI_HSM_STATE_STARTED = 0,
// 	SBI_HSM_STATE_STOPPED,
// 	SBI_HSM_STATE_START_PENDING,
// 	SBI_HSM_STATE_STOP_PENDING,
// 	SBI_HSM_STATE_SUSPENDED,
// 	SBI_HSM_STATE_SUSPEND_PENDING,
// 	SBI_HSM_STATE_RESUME_PENDING,
//};





#include <linux/module.h>
#include <linux/cpu.h>
#include <linux/device.h>

static unsigned int target_cpu = 1; // 默认操作CPU1
module_param(target_cpu, uint, 0644);
MODULE_PARM_DESC(target_cpu, "Target CPU number to hotplug");

static int __init hotplug_init(void)
{
    int ret;
    
    ret = remove_cpu(target_cpu);
    if (ret)
        pr_err("Failed to remove CPU%d: %d\n", target_cpu, ret);
    else
        pr_info("Successfully removed CPU%d\n", target_cpu);
    return 0;
}

static void __exit hotplug_exit(void)
{
    int ret;
    
    ret = add_cpu(target_cpu);
    if (ret)
        pr_err("Failed to add CPU%d: %d\n", target_cpu, ret);
    else
        pr_info("Successfully added CPU%d\n", target_cpu);
}

module_init(hotplug_init);
module_exit(hotplug_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Dynamic CPU hotplug module");
MODULE_AUTHOR("Your Name");
