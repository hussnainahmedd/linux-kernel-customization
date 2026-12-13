# JugarOS Group 7 — Part 3 Memory Management

Zain Ul Hassan (242768), BSCS fifth semester, Air University, Islamabad

OS Lab project supervised by Ma'am Mustafshira Fatima

The `memstat` Linux module exposes system and selected-process memory statistics in `/proc/memstat_g7`. The `memtest` program allocates and touches memory in five controlled stages.

## Build

Boot JugarOS with Linux 6.12.121 and confirm that the running release is `6.12.121-G7-jugaros`. Use its prepared kernel build tree with matching generated headers and `Module.symvers`, a compatible GCC toolchain, GNU Make, binutils and kmod. The tested VMware guest runs Ubuntu 26.04.1 LTS on x86_64 with GCC 15.2.0 and 4096-byte base pages. This project was built and verified on x86_64. The module uses the kernel's `PAGE_SIZE` and memtest queries the host page size at runtime.

From the repository root:

```bash
uname -r
cd part3-memory
test -d "/lib/modules/$(uname -r)/build"
make
modinfo -F vermagic ./memstat.ko
```

If the build link is unavailable, pass `KDIR=/path/to/prepared/kernel/build` to `make` using the prepared tree for the exact release. The build creates `memstat.ko` and `memtest`. `make clean` removes those local build outputs.

## Load and inspect

Use an authorized administrator session inside the JugarOS VM. With the module absent, load it and check the initial RAM and selection report.

```bash
sudo insmod ./memstat.ko
sudo cat /proc/memstat_g7
```

The proc file is root-owned and mode 0600. Its operations require the initial PID namespace and `CAP_SYS_PTRACE` in the initial user namespace. Use an owned test process and keep reports with live addresses private. Module insertion and removal require the VM administrator's approval. Use normal module removal. Loading the verified unsigned, out-of-tree module sets the expected `O` and `E` kernel taint flags, which record module provenance and signature status.

To select an existing positive PID, replace the example below with the PID printed by `memtest`.

```bash
read -r -p 'Enter the memtest PID: ' target_pid
printf '%s\n' "$target_pid" | sudo tee /proc/memstat_g7 >/dev/null
sudo cat /proc/memstat_g7
```

A fresh load reports RAM in pages and KiB with no selected process. Total RAM is the RAM managed by the kernel. Free RAM counts currently unused pages. Available RAM estimates how much memory can be used without swapping, including reclaimable memory. After selection it reports the PID and task name, virtual-memory size, RSS, minor and major thread-group page faults, and the full VMA count. Virtual memory measures mapped address space. RSS measures resident pages. Fault counters include exited threads in the group. Each read is a live sample.

VMA rows give a hexadecimal start address, an exclusive end address and `r` (read), `w` (write), `x` (execute) and `p` (private) or `s` (shared) permissions. A dash denotes an absent permission. The report states how many rows were displayed and marks truncated output. The full count still covers the ordinary mappings even when the list is capped. Architecture-specific gate rows such as x86 `[vsyscall]` can appear separately in native maps. After the selected process exits, its status becomes unavailable and system RAM remains visible.

## Parameters

| Parameter | Default | Inclusive range |
| --- | ---: | --- |
| `threshold_mib` | 80 MiB | 1–1048576 MiB of RSS |
| `interval_ms` | 1000 ms | 250–60000 ms |
| `max_vmas` | 128 | 1–512 rows |

Parameters are read-only after loading. To change them, unload and supply the desired values on insertion.

```bash
sudo rmmod memstat
sudo insmod ./memstat.ko threshold_mib=40 interval_ms=1000 max_vmas=16
```

One MiB is 1,048,576 bytes. The monitor warns when sampled RSS is strictly above the threshold. Exactly 80 MiB at 4096 bytes per page is 20,480 pages. The worker emits at most one warning per sampled above-threshold episode. An RSS sample at or below the threshold resets the episode. Warnings are at least five seconds apart, so a new crossing during cooldown can warn later if RSS stays high. Polling can miss short spikes. A new load clears selection.

## Demonstration

1. Start `./memtest` as an ordinary user in one terminal. It prints its PID and waits before the first allocation.
2. Select that PID in a second terminal using the proc command above. Confirm the PID and task name.
3. Advance with Enter through the cumulative 10, 20, 40, 80 and 100 MiB stages. Each stage touches newly allocated pages and retains earlier allocations. Pause long enough for the worker to sample. Use `sudo journalctl -k -b --no-pager | grep -F 'JugarOS Group 7 memstat:'` to inspect warnings. An 80 MiB payload can produce RSS greater than 80 MiB because the process already has resident memory, including stack, executable and library pages.
4. For automatic pauses use `./memtest --auto 10`. The allowed delay is 1 through 300 seconds. Select the printed PID during the initial pause. Ten seconds per stage is suitable for the default monitor.
5. Let memtest finish and release its mappings. Read the proc report to see the selected target become unavailable with RAM still displayed. If the demonstration calls for teardown, run `sudo rmmod memstat` and `test ! -e /proc/memstat_g7`.

## Acceptance evidence

The [acceptance matrix](ACCEPTANCE.md) records **34 passed, 0 failed and 0 pending**. This is the internal project verification result. The instructor assigns the course grade separately.

The runtime evidence covers both VMA caps, the 40 MiB threshold setting, twelve rejected insertions, repeated teardown and restoration of defaults. Exact RSS equality and the cooldown episode reset were verified with deterministic inputs. Natural numeric PID reuse was unobserved. The process-exit test observed concurrent reads and monitoring without tracing the exact internal worker sample. Kernel diagnostic findings apply to the captured test windows.

## Visual Evidence

These screenshots document the installation and successful boot of the custom JugarOS kernel and the live demonstration of Group 7's memory monitoring module. They supplement the [formal acceptance evidence](ACCEPTANCE.md). The full set of 34 criteria also relies on the verification methods recorded in that matrix.

### 01 — Custom JugarOS Kernel in GRUB

![Custom JugarOS kernel in GRUB](screenshots/01_jugaros_grub_selection.png)

GRUB lists the custom `6.12.121-G7-jugaros` kernel alongside the original Ubuntu fallback kernel.

### 02 — Successful Custom Kernel Boot

![Successful JugarOS kernel boot](screenshots/02_jugaros_successful_boot.png)

The output of `uname -r` confirms that the running kernel is `6.12.121-G7-jugaros`.

### 03 — Loaded Memory Monitoring Module

![Loaded memstat kernel module](screenshots/03_memstat_module_loaded.png)

The loaded `memstat` kernel module exposes its monitoring interface at `/proc/memstat_g7`.

### 04 — System RAM Statistics

![System RAM statistics](screenshots/04_system_ram_statistics.png)

The proc report shows system-wide total and free RAM and an estimate of available memory.

### 05 — Selected Process Memory Statistics

![Selected process memory statistics](screenshots/05_selected_process_memory_statistics.png)

Writing a PID selects the process. The report shows virtual memory, resident memory, minor and major page faults, and the full VMA count.

### 06 — Five Memory Allocation Stages

![Five memtest allocation stages](screenshots/06_memtest_five_allocation_stages.png)

`memtest` grows the cumulative payload to 10, 20, 40, 80 and 100 MiB, touching pages as it allocates them.

### 07 — Kernel RSS Threshold Warning

![Kernel RSS threshold warning](screenshots/07_kernel_rss_threshold_warning.png)

The worker warns when sampled process RSS strictly exceeds the configured 80 MiB threshold. Payload size measures the test allocations. Process RSS also includes other resident pages, such as those used by the executable, libraries and stack.

### 08 — VMA Address Ranges and Permissions

![VMA address ranges and permissions](screenshots/08_vma_address_ranges_permissions.png)

The optional VMA detail shows hexadecimal start and exclusive end addresses, read/write/execute permissions, and whether each mapping is private or shared.

### 09 — Configurable Module Parameters

![Configurable module parameters](screenshots/09_configurable_module_parameters.png)

The load-time parameters are `threshold_mib` (default 80), `interval_ms` (default 1000) and `max_vmas` (default 128). They are read-only once the module is loaded.

### 10 — Process Exit and Memory Cleanup

![Process exit and memory cleanup](screenshots/10_process_exit_and_memory_cleanup.png)

On normal exit, `memtest` releases its allocations. The monitor reports the selected process as unavailable and continues to show system RAM statistics.
