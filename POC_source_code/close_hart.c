/*
 * close_hart.c - hot-remove a target hart through the CPU hotplug interface.
 *
 * First stage of the Odysseus PoC: offline the target CPU so that its
 * hart-local PMP configuration is dropped, which a later stage exploits to
 * tamper with enclave memory.
 */
#include <linux/module.h>
#include <linux/cpu.h>
#include <linux/device.h>

static unsigned int target_cpu = 1; /* Target CPU to hot-remove (default: 1). */
module_param(target_cpu, uint, 0644);
MODULE_PARM_DESC(target_cpu, "Target CPU number to hotplug");

static int __init hotplug_init(void)
{
    int ret;

    /* Offline the target CPU. */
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

    /* Bring the CPU back online on unload. */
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
