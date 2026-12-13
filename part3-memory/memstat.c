// SPDX-License-Identifier: GPL-2.0-only
#define pr_fmt(fmt) "JugarOS Group 7 memstat: " fmt

#include <linux/capability.h>
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/jiffies.h>
#include <linux/kstrtox.h>
#include <linux/mm.h>
#include <linux/mmap_lock.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/mutex.h>
#include <linux/overflow.h>
#include <linux/pid.h>
#include <linux/pid_namespace.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/rcupdate.h>
#include <linux/sched.h>
#include <linux/sched/mm.h>
#include <linux/sched/signal.h>
#include <linux/sched/task.h>
#include <linux/seq_file.h>
#include <linux/seqlock.h>
#include <linux/sizes.h>
#include <linux/uaccess.h>
#include <linux/user_namespace.h>
#include <linux/workqueue.h>
#include <uapi/linux/sysinfo.h>

#define MEMSTAT_PROC_NAME	"memstat_g7"
#define PID_DIGITS_MAX		10
#define PID_INPUT_MAX		(PID_DIGITS_MAX + 1) /* Optional trailing newline. */
#define WARNING_COOLDOWN	(5 * HZ)

#define THRESHOLD_MIN_MIB	1U
#define THRESHOLD_MAX_MIB	1048576U
#define INTERVAL_MIN_MS		250U
#define INTERVAL_MAX_MS		60000U
#define VMA_LIMIT_MIN		1U
#define VMA_LIMIT_MAX		512U

static unsigned int threshold_mib = 80;
static unsigned int interval_ms = 1000;
static unsigned int max_vmas = 128;

static int set_threshold_mib(const char *val, const struct kernel_param *kp)
{
	return param_set_uint_minmax(val, kp, THRESHOLD_MIN_MIB,
				     THRESHOLD_MAX_MIB);
}

static int set_interval_ms(const char *val, const struct kernel_param *kp)
{
	return param_set_uint_minmax(val, kp, INTERVAL_MIN_MS, INTERVAL_MAX_MS);
}

static int set_max_vmas(const char *val, const struct kernel_param *kp)
{
	return param_set_uint_minmax(val, kp, VMA_LIMIT_MIN, VMA_LIMIT_MAX);
}

static const struct kernel_param_ops threshold_mib_ops = {
	.set = set_threshold_mib,
	.get = param_get_uint,
};

static const struct kernel_param_ops interval_ms_ops = {
	.set = set_interval_ms,
	.get = param_get_uint,
};

static const struct kernel_param_ops max_vmas_ops = {
	.set = set_max_vmas,
	.get = param_get_uint,
};

module_param_cb(threshold_mib, &threshold_mib_ops, &threshold_mib, 0444);
MODULE_PARM_DESC(threshold_mib, "RSS threshold in MiB (1-1048576, default 80)");
module_param_cb(interval_ms, &interval_ms_ops, &interval_ms, 0444);
MODULE_PARM_DESC(interval_ms, "Polling interval in ms (250-60000, default 1000)");
module_param_cb(max_vmas, &max_vmas_ops, &max_vmas, 0444);
MODULE_PARM_DESC(max_vmas, "Maximum displayed VMA rows (1-512, default 128)");

struct memstat_target {
	struct pid *pid;
	pid_t number;
	u64 generation;
};

/*
 * The mutex protects selection, warning state, shutdown and requeue decisions.
 * Drop it before task/mm lookup, reference release, mmap locking or fault
 * sampling. seq_file may call us with its own mutex held; worker and selection
 * code never take that mutex. Proc and work handles belong to init and exit.
 */
static DEFINE_MUTEX(state_lock);
static struct memstat_target selected;
static bool stopping;
static bool episode_warned;
static bool warning_emitted;
static unsigned long last_warning;
static struct proc_dir_entry *proc_entry;
static struct delayed_work monitor_work;

/* Set before publishing the proc entry and starting the worker. */
static u64 threshold_pages;
static unsigned long monitor_delay;

static bool memstat_authorized(void)
{
	return task_active_pid_ns(current) == &init_pid_ns &&
	       ns_capable(&init_user_ns, CAP_SYS_PTRACE);
}

/* Take a private PID reference so a concurrent write cannot free it. */
static struct memstat_target memstat_get_target(void)
{
	struct memstat_target target = {};

	mutex_lock(&state_lock);
	if (!stopping) {
		target = selected;
		target.pid = get_pid(selected.pid);
	}
	mutex_unlock(&state_lock);

	return target;
}

/* A successful lookup returns both a task reference and an mm reference. */
static struct mm_struct *memstat_get_mm(struct pid *pid, struct task_struct **task)
{
	struct mm_struct *mm;

	*task = get_pid_task(pid, PIDTYPE_PID);
	if (!*task)
		return NULL;

	mm = get_task_mm(*task);
	if (!mm) {
		put_task_struct(*task);
		*task = NULL;
	}

	return mm;
}

static void memstat_show_pages(struct seq_file *seq, const char *label,
			       unsigned long pages, unsigned long unit_bytes)
{
	u64 bytes;

	/* si_meminfo() supplies mem_unit; process counters use PAGE_SIZE. */
	if (check_mul_overflow((u64)pages, (u64)unit_bytes, &bytes))
		seq_printf(seq, "%s: %lu pages (KiB conversion overflow)\n",
			   label, pages);
	else
		seq_printf(seq, "%s: %lu pages (%llu KiB)\n", label, pages,
			   (unsigned long long)(bytes / SZ_1K));
}

static void memstat_show_system(struct seq_file *seq)
{
	struct sysinfo info;

	si_meminfo(&info);
	memstat_show_pages(seq, "Total RAM", info.totalram, info.mem_unit);
	memstat_show_pages(seq, "Free RAM", info.freeram, info.mem_unit);
	memstat_show_pages(seq, "Available RAM (estimate)", si_mem_available(),
			   PAGE_SIZE);
}

static void memstat_group_faults(struct task_struct *task,
				 unsigned long *minor, unsigned long *major)
{
	struct signal_struct *signal = task->signal;
	seqlock_t *stats_lock = &signal->stats_lock;
	struct task_struct *thread;
	unsigned long irq_flags;
	int sequence = 0;

	/*
	 * A task reference keeps its signal structure alive. Like proc/PID/stat,
	 * start with exited-thread totals and add the live thread list under RCU.
	 * The stats seqlock detects a thread moving between those two sources.
	 * Reset the sums on every retry so a thread cannot be counted twice.
	 */
	for (;;) {
		irq_flags = read_seqbegin_or_lock_irqsave(stats_lock, &sequence);
		*minor = READ_ONCE(signal->min_flt);
		*major = READ_ONCE(signal->maj_flt);

		rcu_read_lock();
		__for_each_thread(signal, thread) {
			*minor += READ_ONCE(thread->min_flt);
			*major += READ_ONCE(thread->maj_flt);
		}
		rcu_read_unlock();

		if (!need_seqretry(stats_lock, sequence))
			break;
		/* An odd marker selects the IRQ-safe locked pass. */
		sequence = 1;
	}
	done_seqretry_irqrestore(stats_lock, sequence, irq_flags);
}

static void memstat_show_vmas(struct seq_file *seq, struct mm_struct *mm)
{
	unsigned int displayed = 0;
	struct vm_area_struct *vma;

	VMA_ITERATOR(iterator, mm, 0);

	/* The mmap lock stabilizes the Maple Tree and the VMA metadata. */
	mmap_read_lock(mm);
	memstat_show_pages(seq, "Virtual memory", mm->total_vm, PAGE_SIZE);
	seq_printf(seq, "VMA count: %d\n", mm->map_count);
	seq_puts(seq, "VMAs (hex start, exclusive hex end, permissions):\n");

	for_each_vma(iterator, vma) {
		vm_flags_t flags = vma->vm_flags;

		seq_printf(seq, "%0*lx-%0*lx %c%c%c%c\n",
			   (int)(2 * sizeof(unsigned long)), vma->vm_start,
			   (int)(2 * sizeof(unsigned long)), vma->vm_end,
			   flags & VM_READ ? 'r' : '-',
			   flags & VM_WRITE ? 'w' : '-',
			   flags & VM_EXEC ? 'x' : '-',
			   flags & VM_MAYSHARE ? 's' : 'p');

		/*
		 * If the seq buffer fills, seq_file retries with a larger buffer
		 * after this callback releases the mmap lock and references.
		 */
		if (++displayed == max_vmas || seq_has_overflowed(seq))
			break;
	}

	seq_printf(seq, "VMA rows displayed: %u%s\n", displayed,
		   displayed < (unsigned int)mm->map_count ? " (truncated)" : "");
	mmap_read_unlock(mm);
}

static int memstat_show(struct seq_file *seq, void *unused)
{
	struct memstat_target target = memstat_get_target();
	unsigned long rss_pages;
	unsigned long minor, major;
	struct task_struct *task;
	char comm[TASK_COMM_LEN];
	struct mm_struct *mm;
	char *ch;

	seq_puts(seq, "JugarOS Group 7 memory statistics (live samples)\n");
	memstat_show_system(seq);
	seq_printf(seq, "RSS threshold: %u MiB\n", threshold_mib);
	seq_printf(seq, "Monitoring interval: %u ms\n", interval_ms);
	seq_printf(seq, "Maximum displayed VMA rows: %u\n", max_vmas);

	if (!target.pid) {
		seq_puts(seq, "Process status: no process selected\n");
		return 0;
	}

	seq_printf(seq, "Selected PID: %d\n", target.number);
	mm = memstat_get_mm(target.pid, &task);
	if (!mm) {
		seq_puts(seq, "Process status: unavailable (task exited or has no userspace mm)\n");
		goto put_target;
	}

	get_task_comm(comm, task);
	for (ch = comm; *ch; ch++) {
		if ((unsigned char)*ch < ' ' || *ch == '\x7f')
			*ch = '?';
	}

	/* For a TID, the name is that thread's; faults cover its whole group. */
	seq_printf(seq, "Process name (selected task): %s\n", comm);
	rss_pages = get_mm_rss_sum(mm);
	memstat_show_pages(seq, "Resident memory (RSS)", rss_pages, PAGE_SIZE);
	seq_printf(seq, "Sampled RSS exceeds threshold: %s\n",
		   rss_pages > threshold_pages ? "yes" : "no");
	memstat_group_faults(task, &minor, &major);
	seq_printf(seq, "Minor page faults (thread group): %lu\n", minor);
	seq_printf(seq, "Major page faults (thread group): %lu\n", major);
	memstat_show_vmas(seq, mm);

	mmput(mm);
	put_task_struct(task);
put_target:
	put_pid(target.pid);
	return 0;
}

static int memstat_open(struct inode *inode, struct file *file)
{
	if (!memstat_authorized())
		return -EPERM;

	return single_open(file, memstat_show, NULL);
}

static ssize_t memstat_read(struct file *file, char __user *buf, size_t count,
			    loff_t *pos)
{
	/* Check the current reader even when seq_file has buffered output. */
	if (!memstat_authorized())
		return -EPERM;

	return seq_read(file, buf, count, pos);
}

static loff_t memstat_seek(struct file *file, loff_t offset, int whence)
{
	if (!memstat_authorized())
		return -EPERM;

	return seq_lseek(file, offset, whence);
}

static ssize_t memstat_write(struct file *file, const char __user *buf,
			     size_t count, loff_t *pos)
{
	char input[PID_INPUT_MAX + 1];
	size_t digits = count;
	struct pid *pid, *old_pid;
	struct task_struct *task;
	struct mm_struct *mm;
	int number, ret;
	size_t i;

	if (!memstat_authorized())
		return -EPERM;
	if (!count)
		return -EINVAL;
	if (count > PID_INPUT_MAX)
		return -E2BIG;
	if (copy_from_user(input, buf, count))
		return -EFAULT;

	if (input[digits - 1] == '\n')
		digits--;
	if (!digits)
		return -EINVAL;
	if (digits > PID_DIGITS_MAX)
		return -E2BIG;
	for (i = 0; i < digits; i++) {
		if (input[i] < '0' || input[i] > '9')
			return -EINVAL;
	}

	input[digits] = '\0';
	ret = kstrtoint(input, 10, &number);
	if (ret)
		return ret;
	if (!number)
		return -EINVAL;

	/* The authorization gate fixes the lookup to the initial PID namespace. */
	pid = find_get_pid(number);
	if (!pid)
		return -ESRCH;

	mm = memstat_get_mm(pid, &task);
	if (!mm) {
		put_pid(pid);
		return -ESRCH;
	}
	mmput(mm);
	put_task_struct(task);

	mutex_lock(&state_lock);
	if (stopping) {
		mutex_unlock(&state_lock);
		put_pid(pid);
		return -ENODEV;
	}

	/* Reselecting the same identity preserves its warning episode. */
	if (pid == selected.pid) {
		mutex_unlock(&state_lock);
		put_pid(pid);
		return count;
	}

	/* Retain the identity so reuse of its number cannot redirect samples. */
	old_pid = selected.pid;
	selected.pid = pid;
	selected.number = number;
	selected.generation++;
	episode_warned = false;
	mutex_unlock(&state_lock);

	put_pid(old_pid);
	return count;
}

static const struct proc_ops memstat_proc_ops = {
	.proc_open	= memstat_open,
	.proc_read	= memstat_read,
	.proc_write	= memstat_write,
	.proc_lseek	= memstat_seek,
	.proc_release	= single_release,
};

static void memstat_monitor(struct work_struct *work)
{
	struct memstat_target target = memstat_get_target();
	unsigned long rss_pages = 0;
	struct task_struct *task;
	struct mm_struct *mm;

	if (target.pid) {
		mm = memstat_get_mm(target.pid, &task);
		if (mm) {
			rss_pages = get_mm_rss_sum(mm);
			mmput(mm);
			put_task_struct(task);
		}
		put_pid(target.pid);
	}

	mutex_lock(&state_lock);
	if (stopping)
		goto unlock;

	/* Reject stale samples and publish any warning before a PID swap. */
	if (target.generation == selected.generation) {
		if (rss_pages <= threshold_pages) {
			episode_warned = false;
		} else if (!episode_warned &&
			   (!warning_emitted ||
			    jiffies - last_warning >= WARNING_COOLDOWN)) {
			pr_warn("PID %d RSS %lu pages exceeds threshold %u MiB\n",
				target.number, rss_pages, threshold_mib);
			episode_warned = true;
			warning_emitted = true;
			last_warning = jiffies;
		}
	}

	/*
	 * A crossing during cooldown can warn on a later tick if still high.
	 * The interval is nominal. Brief spikes between ticks can be missed.
	 */
	schedule_delayed_work(&monitor_work, monitor_delay);
unlock:
	mutex_unlock(&state_lock);
}

static int __init memstat_init(void)
{
	if (threshold_mib < THRESHOLD_MIN_MIB ||
	    threshold_mib > THRESHOLD_MAX_MIB ||
	    interval_ms < INTERVAL_MIN_MS || interval_ms > INTERVAL_MAX_MS ||
	    max_vmas < VMA_LIMIT_MIN || max_vmas > VMA_LIMIT_MAX)
		return -EINVAL;

	/*
	 * Promote before multiplying. Comparing RSS pages to the quotient
	 * implements a strict byte threshold without multiplying sampled RSS.
	 */
	threshold_pages = (u64)threshold_mib * SZ_1M / PAGE_SIZE;
	monitor_delay = msecs_to_jiffies(interval_ms);
	INIT_DELAYED_WORK(&monitor_work, memstat_monitor);

	/* Child proc entries inherit the proc root's UID and GID. */
	proc_entry = proc_create(MEMSTAT_PROC_NAME, 0600, NULL, &memstat_proc_ops);
	if (!proc_entry) {
		pr_err("could not create /proc/" MEMSTAT_PROC_NAME "\n");
		return -ENOMEM;
	}

	mutex_lock(&state_lock);
	schedule_delayed_work(&monitor_work, monitor_delay);
	mutex_unlock(&state_lock);

	pr_info("monitoring through /proc/" MEMSTAT_PROC_NAME "\n");
	return 0;
}

static void __exit memstat_exit(void)
{
	struct pid *pid;

	mutex_lock(&state_lock);
	stopping = true;
	mutex_unlock(&state_lock);

	/* Both rundown paths may wait for callbacks that need state_lock. */
	proc_remove(proc_entry);
	cancel_delayed_work_sync(&monitor_work);

	/* Both callback sources are now drained, so the selection is private. */
	pid = selected.pid;
	selected.pid = NULL;
	put_pid(pid);
	pr_info("monitor removed\n");
}

module_init(memstat_init);
module_exit(memstat_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Zain Ul Hassan");
MODULE_DESCRIPTION("JugarOS Group 7 Part 3 - Memory Management");
MODULE_VERSION("1.0");
