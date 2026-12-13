// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/rcupdate.h>
#include <uapi/linux/sched.h>

static int filter_policy = -1;
module_param(filter_policy, int, 0644);
MODULE_PARM_DESC(filter_policy, "Filter by scheduling policy (-1=all, 0=OTHER, 1=FIFO, 2=RR, 3=BATCH, 5=IDLE)");

static int min_nice = -20;
module_param(min_nice, int, 0644);
MODULE_PARM_DESC(min_nice, "Minimum nice value to display (default -20)");

static int max_nice = 19;
module_param(max_nice, int, 0644);
MODULE_PARM_DESC(max_nice, "Maximum nice value to display (default 19)");

static const char *policy_to_str(unsigned int policy)
{
	switch (policy) {
	case SCHED_NORMAL:
		return "SCHED_OTHER";
	case SCHED_FIFO:
		return "SCHED_FIFO";
	case SCHED_RR:
		return "SCHED_RR";
	case SCHED_BATCH:
		return "SCHED_BATCH";
	case SCHED_IDLE:
		return "SCHED_IDLE";
#ifdef SCHED_DEADLINE
	case SCHED_DEADLINE:
		return "SCHED_DEADLINE";
#endif
	default:
		return "UNKNOWN";
	}
}

static int schedinfo_show(struct seq_file *m, void *v)
{
	struct task_struct *task;
	int count = 0;

	seq_printf(m, "JugarOS Group 7 - /proc/schedinfo_g7 (filter_policy=%d, nice=[%d..%d])\n",
		   filter_policy, min_nice, max_nice);
	seq_printf(m, "%-7s %-16s %-5s %-15s %-10s %-10s %-10s\n",
		   "PID", "NAME", "NICE", "POLICY", "NVCSW", "NIVCSW", "TOTAL_CSW");
	seq_puts(m, "-------------------------------------------------------------------------------\n");

	rcu_read_lock();
	for_each_process(task) {
		int nice = task_nice(task);
		unsigned int pol = task->policy;
		unsigned long nvcsw = task->nvcsw;
		unsigned long nivcsw = task->nivcsw;

		if (filter_policy != -1 && (int)pol != filter_policy)
			continue;
		if (nice < min_nice || nice > max_nice)
			continue;

		seq_printf(m, "%-7d %-16s %-5d %-15s %-10lu %-10lu %-10lu\n",
			   task_pid_nr(task), task->comm, nice,
			   policy_to_str(pol), nvcsw, nivcsw, nvcsw + nivcsw);
		count++;
	}
	rcu_read_unlock();

	seq_printf(m, "Total matching processes: %d\n", count);
	return 0;
}

static int schedinfo_open(struct inode *inode, struct file *file)
{
	return single_open(file, schedinfo_show, NULL);
}

static const struct proc_ops schedinfo_proc_ops = {
	.proc_open    = schedinfo_open,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
};

static int __init schedinfo_init(void)
{
	if (!proc_create("schedinfo_g7", 0444, NULL, &schedinfo_proc_ops)) {
		pr_err("JugarOS: failed to create /proc/schedinfo_g7\n");
		return -ENOMEM;
	}
	pr_info("JugarOS: /proc/schedinfo_g7 loaded (filter_policy=%d, nice=[%d..%d])\n",
		filter_policy, min_nice, max_nice);
	return 0;
}

static void __exit schedinfo_exit(void)
{
	remove_proc_entry("schedinfo_g7", NULL);
	pr_info("JugarOS: /proc/schedinfo_g7 unloaded\n");
}

module_init(schedinfo_init);
module_exit(schedinfo_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Waleed Abdullah (242789) - JugarOS Group 7");
MODULE_DESCRIPTION("Group 7 /proc/schedinfo_g7 process scheduler info module");
