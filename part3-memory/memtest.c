#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

/*
 * JugarOS Group 7, Part 3 - Memory Management
 * Zain Ul Hassan, Roll Number 242768, Air University, Islamabad
 */

#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

#define BYTES_PER_MIB 1048576UL
#define MAX_DELAY_SECONDS 300

static const size_t stage_mib[] = {10, 20, 40, 80, 100};
enum { STAGE_COUNT = sizeof(stage_mib) / sizeof(stage_mib[0]) };

struct mapping {
	void *address;
	size_t length;
};

static volatile sig_atomic_t stop_signal;

static void request_stop(int signo)
{
	stop_signal = signo;
}

static int install_handlers(sigset_t *stop_signals)
{
	struct sigaction action = {0};

	action.sa_handler = request_stop;
	if (sigemptyset(stop_signals) == -1 ||
	    sigaddset(stop_signals, SIGINT) == -1 ||
	    sigaddset(stop_signals, SIGTERM) == -1 ||
	    sigemptyset(&action.sa_mask) == -1 ||
	    sigaction(SIGINT, &action, NULL) == -1 ||
	    sigaction(SIGTERM, &action, NULL) == -1 ||
	    sigprocmask(SIG_UNBLOCK, stop_signals, NULL) == -1) {
		perror("Configure termination signals");
		return -1;
	}

	/* A closed output pipe should produce a write error and reach cleanup. */
	action.sa_handler = SIG_IGN;
	if (sigaction(SIGPIPE, &action, NULL) == -1) {
		perror("Configure SIGPIPE");
		return -1;
	}
	return 0;
}

static void print_usage(FILE *stream)
{
	fputs("Usage\n"
	      "  ./memtest                 Interactive mode (default)\n"
	      "  ./memtest --auto SECONDS  Timed mode, 1 through 300 seconds\n"
	      "  ./memtest --help          Show usage\n"
	      "Use at least 10 seconds per stage for a default-monitor demo.\n"
	      "Short delays may miss the monitor's sampling interval or cooldown.\n",
	      stream);
}

static int parse_delay(const char *text)
{
	int value = 0;

	for (; *text != '\0'; ++text) {
		int digit;

		if (*text < '0' || *text > '9')
			return -1;
		digit = *text - '0';
		if (value > (MAX_DELAY_SECONDS - digit) / 10)
			return -1;
		value = value * 10 + digit;
	}
	return value > 0 ? value : -1;
}

static int flush_output(void)
{
	if (fflush(stdout) == EOF) {
		perror("Flush standard output");
		return -1;
	}
	if (ferror(stdout)) {
		fputs("Standard output write failed.\n", stderr);
		return -1;
	}
	return 0;
}

static int wait_for_stage(int delay, const char *prompt,
			  const sigset_t *stop_signals)
{
	const struct timespec timeout = {.tv_sec = delay, .tv_nsec = 0};
	sigset_t previous_mask;
	int result = -1;

	if (delay == 0)
		puts(prompt);
	else
		printf("Waiting %d second(s).\n", delay);
	if (flush_output() == -1)
		return -1;

	/*
	 * Block the stop signals across the flag check. pselect atomically
	 * restores the previous mask while waiting, so a stop cannot be lost
	 * between checking the flag and going to sleep.
	 */
	if (sigprocmask(SIG_BLOCK, stop_signals, &previous_mask) == -1) {
		perror("Block termination signals before wait");
		return -1;
	}
	while (!stop_signal) {
		fd_set input;
		ssize_t count;
		char ch;
		int ready;

		FD_ZERO(&input);
		FD_SET(STDIN_FILENO, &input);
		ready = pselect(delay == 0 ? STDIN_FILENO + 1 : 0,
				delay == 0 ? &input : NULL, NULL, NULL,
				delay == 0 ? NULL : &timeout, &previous_mask);
		if (ready == -1) {
			if (errno == EINTR)
				continue;
			perror("Wait for next stage");
			break;
		}
		if (stop_signal)
			break;
		if (delay != 0) {
			result = 0;
			break;
		}

		/* Read one byte to leave later Enter presses for later prompts. */
		count = read(STDIN_FILENO, &ch, 1);
		if (count == -1) {
			if (errno == EINTR)
				continue;
			perror("Read standard input");
			break;
		}
		if (count == 0) {
			fputs("Standard input ended before the requested Enter.\n",
			      stderr);
			break;
		}
		if (ch == '\n') {
			result = 0;
			break;
		}
	}
	if (sigprocmask(SIG_SETMASK, &previous_mask, NULL) == -1) {
		perror("Restore signal mask after wait");
		return -1;
	}
	return stop_signal ? -1 : result;
}

static size_t touch_pages(const struct mapping *mapping, size_t page_size)
{
	volatile unsigned char *bytes = mapping->address;
	size_t offset = 0;
	size_t touched = 0;

	/*
	 * mmap establishes virtual mappings. The first write to each anonymous
	 * page generally allocates physical backing and causes a minor fault.
	 * These pages can later be reclaimed or swapped.
	 */
	while (!stop_signal && offset < mapping->length) {
		bytes[offset] = 1;
		++touched;
		/* The last page may be partial. Check before adding to offset. */
		if (mapping->length - offset <= page_size)
			break;
		offset += page_size;
	}
	return touched;
}

static int report_stage(size_t stage, size_t total_bytes, size_t new_bytes,
			size_t new_pages, size_t total_pages,
			const struct rusage *baseline)
{
	struct rusage current;

	if (getrusage(RUSAGE_SELF, &current) == -1) {
		perror("Read stage page fault counters");
		return -1;
	}

	printf("\nStage %zu/%zu\n", stage + 1, (size_t)STAGE_COUNT);
	printf("Cumulative allocation: %zu MiB (%zu requested bytes)\n",
	       stage_mib[stage], total_bytes);
	printf("New allocation: %zu requested bytes\n", new_bytes);
	printf("Touched allocation pages: %zu new, %zu cumulative\n",
	       new_pages, total_pages);
	printf("Process page faults (RUSAGE_SELF): minor %ld, major %ld\n",
	       current.ru_minflt, current.ru_majflt);
	if (baseline->ru_minflt >= 0 && baseline->ru_majflt >= 0 &&
	    current.ru_minflt >= baseline->ru_minflt &&
	    current.ru_majflt >= baseline->ru_majflt) {
		printf("Process faults since baseline: minor +%ld, major +%ld\n",
		       current.ru_minflt - baseline->ru_minflt,
		       current.ru_majflt - baseline->ru_majflt);
	} else {
		puts("Process fault changes unavailable for these counter values.");
	}
	return flush_output();
}

static int release_mappings(const struct mapping *mappings, size_t count)
{
	size_t released = 0;
	size_t released_bytes = 0;

	for (size_t i = count; i > 0; --i) {
		const struct mapping *mapping = &mappings[i - 1];

		if (munmap(mapping->address, mapping->length) == -1) {
			fprintf(stderr, "munmap failed for stage %zu: %s\n",
				i, strerror(errno));
			continue;
		}
		++released;
		released_bytes += mapping->length;
	}

	printf("Cleanup: unmapped %zu of %zu mapping(s), %zu requested bytes released.\n",
	       released, count, released_bytes);
	if (flush_output() == -1)
		return -1;
	return released == count ? 0 : -1;
}

int main(int argc, char *argv[])
{
	struct mapping mappings[STAGE_COUNT] = {0};
	struct rusage baseline;
	sigset_t stop_signals;
	size_t mapped = 0, total_bytes = 0, total_pages = 0;
	size_t page_size;
	long page_size_value;
	int cleanup_result;
	int delay = 0;
	int status = EXIT_FAILURE;

	if (argc == 2 && strcmp(argv[1], "--help") == 0) {
		print_usage(stdout);
		return flush_output() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
	}
	if (argc == 3 && strcmp(argv[1], "--auto") == 0)
		delay = parse_delay(argv[2]);
	if ((argc != 1 && delay == 0) || delay < 0) {
		fputs("Expected --help or --auto with a delay from 1 to 300 seconds.\n",
		      stderr);
		print_usage(stderr);
		return EXIT_FAILURE;
	}
	if (install_handlers(&stop_signals) == -1)
		return EXIT_FAILURE;

	puts("JugarOS Group 7 Memory Test");
	puts("Student: Zain Ul Hassan (Roll Number 242768)");
	printf("PID: %jd\n", (intmax_t)getpid());
	if (flush_output() == -1)
		goto cleanup;

	errno = 0;
	page_size_value = sysconf(_SC_PAGESIZE);
	if (page_size_value <= 0) {
		if (errno != 0)
			perror("Read system page size");
		else
			fputs("System page size is unavailable.\n", stderr);
		goto cleanup;
	}
	if ((uintmax_t)page_size_value > SIZE_MAX) {
		fputs("System page size cannot be represented as size_t.\n", stderr);
		goto cleanup;
	}
	page_size = (size_t)page_size_value;
	printf("System page size: %zu bytes\n", page_size);
	puts("Allocation units: 1 MiB = 1048576 bytes.");
	puts("Requested bytes and touched pages describe the workload. RSS is sampled separately.");
	print_usage(stdout);

	if (wait_for_stage(delay, "Select the PID, then press Enter for Stage 1.",
			   &stop_signals) == -1)
		goto cleanup;
	if (getrusage(RUSAGE_SELF, &baseline) == -1) {
		perror("Read baseline page fault counters");
		goto cleanup;
	}
	printf("Baseline process page faults (RUSAGE_SELF): minor %ld, major %ld\n",
	       baseline.ru_minflt, baseline.ru_majflt);
	if (flush_output() == -1)
		goto cleanup;

	for (size_t stage = 0; stage < STAGE_COUNT && !stop_signal; ++stage) {
		size_t target_bytes, new_bytes, new_pages;
		void *address;

		if (stage_mib[stage] > SIZE_MAX / BYTES_PER_MIB) {
			fputs("Stage size would overflow size_t.\n", stderr);
			goto cleanup;
		}
		target_bytes = stage_mib[stage] * (size_t)BYTES_PER_MIB;
		if (target_bytes <= total_bytes) {
			fputs("Stage sizes must increase.\n", stderr);
			goto cleanup;
		}
		new_bytes = target_bytes - total_bytes;
		address = mmap(NULL, new_bytes, PROT_READ | PROT_WRITE,
			       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (address == MAP_FAILED) {
			fprintf(stderr, "mmap failed for stage %zu: %s\n",
				stage + 1, strerror(errno));
			goto cleanup;
		}
		/* Record ownership before touching pages, in case of interruption. */
		mappings[mapped++] = (struct mapping){address, new_bytes};
		total_bytes = target_bytes;
		new_pages = touch_pages(&mappings[mapped - 1], page_size);
		/* Each counted page accounts for at least one requested byte. */
		total_pages += new_pages;
		if (stop_signal ||
		    report_stage(stage, total_bytes, new_bytes, new_pages,
				 total_pages, &baseline) == -1)
			goto cleanup;
		if (wait_for_stage(delay, stage + 1 == STAGE_COUNT ?
				   "Press Enter to finish and release memory." :
				   "Press Enter to begin the next stage.",
				   &stop_signals) == -1)
			goto cleanup;
	}
	status = EXIT_SUCCESS;

cleanup:
	cleanup_result = release_mappings(mappings, mapped);
	if (stop_signal) {
		fprintf(stderr, "Test interrupted by signal %d.\n", (int)stop_signal);
		if (cleanup_result == 0)
			return 128 + (int)stop_signal;
	}
	return cleanup_result == 0 ? status : EXIT_FAILURE;
}
