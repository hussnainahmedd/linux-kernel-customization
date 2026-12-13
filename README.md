# JugarOS — Part 2: Process Scheduler (Group 7)

- **Course:** OS Lab Final Semester Project (45 Marks)
- **Instructor:** Ma'am Mustafshira Fatima
- **OS Name:** `JugarOS` (`6.12.121-G7-jugaros`)
- **Author (Part 2):** Waleed Abdullah (Roll No. `242789`)
- **Group 7 Roll Nos:** `242816`, `242789`, `242768`, `242714`

## What Part 2 Implements
1. **`SCHED_RR` Time Slice (`include/linux/sched/rt.h`):**
   Changed `RR_TIMESLICE` from `(100 * HZ / 1000)` (100 ms) to `(200 * HZ / 1000)` (**200 ms**, per `((7 mod 4) + 1) * 50 ms`) and rebuilt the kernel incrementally.
2. **Loadable Kernel Module (`schedinfo.c` + `Makefile`):**
   Creates `/proc/schedinfo_g7` listing every process's `PID`, `NAME`, `NICE`, `POLICY`, `NVCSW`, `NIVCSW`, and `TOTAL_CSW`.
   - **Bonus Module Parameters:** `filter_policy` (`-1`=all, `0`=OTHER, `1`=FIFO, `2`=RR, `3`=BATCH, `5`=IDLE), `min_nice` (default `-20`), and `max_nice` (default `19`).
3. **User-Space Scheduler Benchmark (`schedtest.c`):**
   Pins CPU-bound workers to CPU 0 and measures CPU time, CPU share %, and context switches for:
   - `SCHED_OTHER` with `nice=0`, `nice=5`, `nice=10`
   - `SCHED_RR` with priorities `20`, `20`, `10`

## Bonus: Before vs. After `RR_TIMESLICE` Change
| Metric / Worker | Before (`100.00 ms`) | After (`200.00 ms`) |
|---|---|---|
| `sched_rr_get_interval()` | `100.00 ms` | `200.00 ms` |
| `SCHED_OTHER nice=0` Share | `69.59%` (`2.088s`) | `69.56%` (`2.088s`) |
| `SCHED_OTHER nice=5` Share | `22.86%` (`0.686s`) | `22.87%` (`0.687s`) |
| `SCHED_OTHER nice=10` Share | `7.55%` (`0.227s`) | `7.57%` (`0.227s`) |
| `SCHED_RR prio=20` Involuntary CSW | `12` / `21` | `2` / `1` |

**Explanation:** `SCHED_OTHER` (CFS/EEVDF) is unaffected by `RR_TIMESLICE`, so `nice=0/5/10` keep nearly identical CPU shares (~70% / ~23% / ~7.5%). For `SCHED_RR`, doubling `RR_TIMESLICE` from `100 ms` to `200 ms` allows each `SCHED_RR` task to hold CPU 0 twice as long before round-robin preemption, drastically reducing involuntary context switches (`nivcsw`).

## Build & Verify
```bash
make
sudo insmod schedinfo.ko
cat /proc/schedinfo_g7 | head -n 20
sudo rmmod schedinfo && sudo insmod schedinfo.ko min_nice=-20 max_nice=-1
gcc -Wall -Wextra -o schedtest schedtest.c
sudo ./schedtest
```

## Verification Screenshots
![Part 2 Ubuntu Terminal schedtest and /proc/schedinfo_g7](screenshots/part2_ubuntu_terminal.png)
![Part 2 schedtest and /proc/schedinfo_g7](screenshots/part2_schedtest_and_proc.png)
![Part 2 /proc/schedinfo_g7 filtered by nice range](screenshots/part2_filter.png)
