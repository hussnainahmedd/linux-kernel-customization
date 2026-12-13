#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>
#include <errno.h>
#include <string.h>

struct worker_result {
	char label[32];
	int pid;
	double cpu_sec;
	long vol_csw;
	long invol_csw;
};

static void pin_to_cpu0(void)
{
	cpu_set_t set;
	CPU_ZERO(&set);
	CPU_SET(0, &set);
	sched_setaffinity(0, sizeof(set), &set);
}

static void burn_cpu(int duration_sec)
{
	struct timespec start, now;
	volatile unsigned long x = 0;
	clock_gettime(CLOCK_MONOTONIC, &start);
	while (1) {
		for (int i = 0; i < 100000; i++)
			x += i;
		clock_gettime(CLOCK_MONOTONIC, &now);
		double elapsed = (now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1e9;
		if (elapsed >= duration_sec)
			break;
	}
}

static void run_nice_test(int duration_sec)
{
	int nice_vals[3] = {0, 5, 10};
	int pipes[3][2];
	pid_t pids[3];

	printf("\n--- Part A: SCHED_OTHER with Different Nice Values (CPU 0, %ds) ---\n", duration_sec);
	for (int i = 0; i < 3; i++) {
		pipe(pipes[i]);
		pids[i] = fork();
		if (pids[i] == 0) {
			close(pipes[i][0]);
			pin_to_cpu0();
			setpriority(PRIO_PROCESS, 0, nice_vals[i]);
			burn_cpu(duration_sec);

			struct rusage ru;
			getrusage(RUSAGE_SELF, &ru);
			struct worker_result res;
			snprintf(res.label, sizeof(res.label), "nice=%d", nice_vals[i]);
			res.pid = getpid();
			res.cpu_sec = (ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) +
				      (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6;
			res.vol_csw = ru.ru_nvcsw;
			res.invol_csw = ru.ru_nivcsw;
			write(pipes[i][1], &res, sizeof(res));
			close(pipes[i][1]);
			_exit(0);
		}
		close(pipes[i][1]);
	}

	struct worker_result results[3];
	double total_cpu = 0.0;
	for (int i = 0; i < 3; i++) {
		read(pipes[i][0], &results[i], sizeof(results[i]));
		close(pipes[i][0]);
		waitpid(pids[i], NULL, 0);
		total_cpu += results[i].cpu_sec;
	}

	printf("%-14s %-8s %-10s %-10s %-10s %-10s\n",
	       "CONFIG", "PID", "CPU_SEC", "SHARE(%)", "VOL_CSW", "INVOL_CSW");
	for (int i = 0; i < 3; i++) {
		double share = total_cpu > 0 ? (results[i].cpu_sec / total_cpu) * 100.0 : 0.0;
		printf("%-14s %-8d %-10.3f %-10.2f %-10ld %-10ld\n",
		       results[i].label, results[i].pid, results[i].cpu_sec, share,
		       results[i].vol_csw, results[i].invol_csw);
	}
}

static void run_rr_test(int duration_sec)
{
	int prios[3] = {20, 20, 10};
	int pipes[3][2];
	pid_t pids[3];

	printf("\n--- Part B: SCHED_RR with Different Priorities (CPU 0, %ds) ---\n", duration_sec);
	for (int i = 0; i < 3; i++) {
		pipe(pipes[i]);
		pids[i] = fork();
		if (pids[i] == 0) {
			close(pipes[i][0]);
			pin_to_cpu0();
			struct sched_param sp = { .sched_priority = prios[i] };
			if (sched_setscheduler(0, SCHED_RR, &sp) != 0) {
				perror("sched_setscheduler(SCHED_RR) [run with sudo]");
			}
			burn_cpu(duration_sec);

			struct rusage ru;
			getrusage(RUSAGE_SELF, &ru);
			struct worker_result res;
			snprintf(res.label, sizeof(res.label), "RR prio=%d", prios[i]);
			res.pid = getpid();
			res.cpu_sec = (ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) +
				      (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6;
			res.vol_csw = ru.ru_nvcsw;
			res.invol_csw = ru.ru_nivcsw;
			write(pipes[i][1], &res, sizeof(res));
			close(pipes[i][1]);
			_exit(0);
		}
		close(pipes[i][1]);
	}

	struct worker_result results[3];
	double total_cpu = 0.0;
	for (int i = 0; i < 3; i++) {
		read(pipes[i][0], &results[i], sizeof(results[i]));
		close(pipes[i][0]);
		waitpid(pids[i], NULL, 0);
		total_cpu += results[i].cpu_sec;
	}

	printf("%-14s %-8s %-10s %-10s %-10s %-10s\n",
	       "CONFIG", "PID", "CPU_SEC", "SHARE(%)", "VOL_CSW", "INVOL_CSW");
	for (int i = 0; i < 3; i++) {
		double share = total_cpu > 0 ? (results[i].cpu_sec / total_cpu) * 100.0 : 0.0;
		printf("%-14s %-8d %-10.3f %-10.2f %-10ld %-10ld\n",
		       results[i].label, results[i].pid, results[i].cpu_sec, share,
		       results[i].vol_csw, results[i].invol_csw);
	}
}

int main(void)
{
	struct sched_param sp = { .sched_priority = 10 };
	struct timespec ts;

	printf("=== JugarOS Group 7 Scheduler Test (schedtest) ===\n");
	if (sched_setscheduler(0, SCHED_RR, &sp) == 0) {
		if (sched_rr_get_interval(0, &ts) == 0) {
			double ms = ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
			printf("Current SCHED_RR time slice: %.2f ms\n", ms);
		}
		struct sched_param norm = { .sched_priority = 0 };
		sched_setscheduler(0, SCHED_OTHER, &norm);
	} else {
		printf("Note: Run with sudo to test SCHED_RR priorities (%s)\n", strerror(errno));
	}

	run_nice_test(3);
	run_rr_test(3);
	return 0;
}
