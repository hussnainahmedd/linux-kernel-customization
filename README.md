<div align="center">

# 🐧 JugarOS

### A customized Linux kernel, built from source by Group 7

**Custom system calls · a 200 ms round-robin scheduler · live memory monitoring · a character device driver**

[![Kernel](https://img.shields.io/badge/Kernel-6.12.121--G7--jugaros-2ea44f?style=for-the-badge&logo=linux&logoColor=white)](https://www.kernel.org/)
[![Group](https://img.shields.io/badge/Group-7-0969da?style=for-the-badge)](https://github.com/hussnainahmedd/JugarOS)
[![University](https://img.shields.io/badge/Air%20University-Islamabad-8250df?style=for-the-badge)](https://github.com/hussnainahmedd/JugarOS)
[![Course](https://img.shields.io/badge/OS%20Lab-Final%20Semester%20Project-d29922?style=for-the-badge)](https://github.com/hussnainahmedd/JugarOS)

*Design, Customization and Recompilation of the Linux Kernel — OS Lab Final Semester Project (45 marks)*
*Instructor: Ma'am Mustafshira Fatima · Air University, Islamabad*

<img src="https://raw.githubusercontent.com/hussnainahmedd/JugarOS/part1-syscalls/screenshots/part1_verification.png" alt="JugarOS verification — uname -r, boot banner and syscall test" width="860">

</div>

---

## ✨ What is JugarOS?

JugarOS is not a theme or a wallpaper pack. It is a real Linux **6.12.121** kernel, downloaded from
[kernel.org](https://www.kernel.org/), modified in four different subsystems, recompiled, installed
in a VMware virtual machine, and booted as `6.12.121-G7-jugaros`.

Every number in the system comes from our group number, **G = 7**:

| Parameter | Formula | JugarOS value |
|---|---|---:|
| `SCHED_RR` time slice | `((7 mod 4) + 1) × 50 ms` | **200 ms** |
| Memory warning threshold | Group 7 threshold | **80 MB** |
| Device buffer | Group 7 buffer size | **4 KB** |
| Scheduler interface | `/proc/schedinfo_g<G>` | `/proc/schedinfo_g7` |
| Memory interface | `/proc/memstat_g<G>` | `/proc/memstat_g7` |
| Character device | `/dev/group<G>` | `/dev/group7` |

At boot, the kernel introduces itself in `dmesg`:

```text
JugarOS - Group 7 - Roll Nos: 242816, 242789, 242768, 242714
```

## 👥 The Team

One subsystem per member. Each part lives on its own branch, with its own commits, README,
build log, test log and screenshots — exactly the way the project was divided.

| Part | Subsystem | Member | Roll No. | Branch |
|---:|---|---|---:|---|
| **1** | Kernel Build & System Calls | Hussnain Ahmad | `242816` | [`part1-syscalls`](https://github.com/hussnainahmedd/JugarOS/tree/part1-syscalls) |
| **2** | Process Scheduler | Waleed Abdullah | `242789` | [`part2-scheduler`](https://github.com/hussnainahmedd/JugarOS/tree/part2-scheduler) |
| **3** | Memory Management | Zain Ul Hassan | `242768` | [`part3-memory`](https://github.com/hussnainahmedd/JugarOS/tree/part3-memory) |
| **4** | Device Driver & I/O | Razi Ul Hassan | `242714` | [`driver`](https://github.com/hussnainahmedd/JugarOS/tree/driver) |

## 🧭 How the Four Parts Fit Together

```mermaid
flowchart TD
    A["Linux 6.12.121 source<br/>kernel.org"] --> B["Small config<br/>make localmodconfig"]
    B --> C["JugarOS kernel<br/>6.12.121-G7-jugaros"]
    C --> D["Part 1<br/>System calls 463 · 464 · 465"]
    C --> E["Part 2<br/>SCHED_RR 200 ms<br/>/proc/schedinfo_g7"]
    C --> F["Part 3<br/>Memory monitor<br/>/proc/memstat_g7"]
    C --> G["Part 4<br/>Character driver<br/>/dev/group7"]
    D --> H["g7_test"]
    E --> I["schedtest"]
    F --> J["memtest"]
    G --> K["devtest"]
```

---

## 🔧 Part 1 — Kernel Build & Custom System Calls

**Hussnain Ahmad · `242816` · branch [`part1-syscalls`](https://github.com/hussnainahmedd/JugarOS/tree/part1-syscalls)**

The foundation every other part boots on: a lean, bootable, custom-named kernel with three
brand-new system calls.

- **Small, honest config** — built with `make localmodconfig` and `CONFIG_DEBUG_INFO_NONE=y`,
  so the kernel contains the drivers the VM actually uses instead of thousands it never will.
- **Custom identity** — `EXTRAVERSION = -G7-jugaros`, so `uname -r` reports
  `6.12.121-G7-jugaros`, plus the Group 7 boot banner in `init/main.c`.
- **Three new system calls** in `kernel/g7_syscalls.c`, wired through
  `arch/x86/entry/syscalls/syscall_64.tbl`, `include/linux/syscalls.h` and `kernel/Makefile`:

| No. | System call | What it returns |
|---:|---|---|
| `463` | `g7_procinfo` | Calling process `pid`, `ppid`, `uid`, `gid`, `comm[16]`, `nice` via `copy_to_user` |
| `464` | `g7_info` | Group 7 parameters: group, 200 ms slice, 80 MB threshold, 4 KB buffer, `JugarOS` |
| `465` | `g7_procinfo_pid` | Bonus: the same process info for any given PID |

- **Proper error handling** — `-EFAULT` for `NULL`/bad pointers, `-EINVAL` for `pid <= 0`,
  `-ESRCH` for a PID that does not exist.
- **Verified live** — `g7_test.c` exercises all three calls plus the error cases through
  `syscall()`, with real output in `test_log.txt` and the screenshot at the top of this page.

## ⏱️ Part 2 — Process Scheduler

**Waleed Abdullah · `242789` · branch [`part2-scheduler`](https://github.com/hussnainahmedd/JugarOS/tree/part2-scheduler)**

- **`RR_TIMESLICE` doubled** in `include/linux/sched/rt.h`: `100 ms → 200 ms`, then the kernel
  was rebuilt incrementally.
- **`/proc/schedinfo_g7`** — a loadable module listing every process's `PID`, `NAME`, `NICE`,
  `POLICY` and voluntary/involuntary/total context switches, with bonus module parameters
  `filter_policy`, `min_nice` and `max_nice`.
- **`schedtest`** — pins CPU-bound workers to CPU 0 and measures real CPU shares for
  `SCHED_OTHER` at `nice=0/5/10` and `SCHED_RR` at priorities `20/20/10`.

**Measured before vs. after the 200 ms change:**

| Metric | Before (100 ms) | After (200 ms) |
|---|---:|---:|
| `sched_rr_get_interval()` | `100.00 ms` | `200.00 ms` |
| `SCHED_OTHER nice=0` share | `69.59%` | `69.56%` |
| `SCHED_OTHER nice=5` share | `22.86%` | `22.87%` |
| `SCHED_OTHER nice=10` share | `7.55%` | `7.57%` |
| `SCHED_RR prio=20` involuntary switches | `12 / 21` | `2 / 1` |

The lesson in the numbers: `SCHED_OTHER` (CFS/EEVDF) ignores `RR_TIMESLICE`, so its shares
barely move — while `SCHED_RR` tasks now hold the CPU twice as long, and involuntary context
switches collapse.

<img src="https://raw.githubusercontent.com/hussnainahmedd/JugarOS/part2-scheduler/screenshots/part2_schedtest_and_proc.png" alt="Part 2 — schedtest and /proc/schedinfo_g7" width="860">

## 🧠 Part 3 — Memory Management

**Zain Ul Hassan · `242768` · branch [`part3-memory`](https://github.com/hussnainahmedd/JugarOS/tree/part3-memory)**

- **`/proc/memstat_g7`** — a loadable module reporting total, free and available RAM, and —
  for a PID written to it — virtual size, resident pages (RSS), minor/major page faults,
  the full VMA count, and VMA ranges with `rwx` permissions.
- **80 MB RSS warning** — a kernel worker warns when the selected process crosses the Group 7
  threshold, with runtime parameters `threshold_mib`, `interval_ms` and `max_vmas`.
- **`memtest`** — allocates and touches memory in five controlled stages
  (10 → 20 → 40 → 80 → 100 MiB) so the warning can be watched happening live.
- **Acceptance evidence: 34 passed, 0 failed, 0 pending**, recorded in the branch's
  acceptance matrix with ten verification screenshots.

<img src="https://raw.githubusercontent.com/hussnainahmedd/JugarOS/part3-memory/part3-memory/screenshots/02_jugaros_successful_boot.png" alt="Part 3 — JugarOS successful boot" width="860">

## 🔌 Part 4 — Device Driver & I/O

**Razi Ul Hassan · `242714` · branch [`driver`](https://github.com/hussnainahmedd/JugarOS/tree/driver)**

- **`/dev/group7`** — a real character device driver (`group_dev.c`) with a dynamically
  allocated device number and automatic device-node creation.
- **4 KB internal buffer** with `open` / `release` / `read` / `write`, protected by a **mutex**
  so concurrent writers cannot corrupt each other's data.
- **`GROUP7_IOCTL_CLEAR`** — an ioctl that clears the buffer and returns how many bytes it held.
- **Blocking reads** with a wait queue, and non-blocking reads returning `-EAGAIN` when empty.
- **All 6 driver tests passed** on `6.12.121-G7-jugaros`: open, write, read-back, ioctl clear,
  two concurrent writers, and retrieving 20 messages.

---

## 🚀 Build & Verify

JugarOS runs in a VMware VM (Ubuntu 26.04.1 LTS guest, 4 CPUs, 4 GB RAM). The short version:

```bash
# 1. Get the kernel source
wget https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.12.121.tar.xz
tar -xf linux-6.12.121.tar.xz
cd linux-6.12.121

# 2. Configure small — this is the step that keeps the build lean
make localmodconfig
./scripts/config --disable SYSTEM_TRUSTED_KEYS --disable SYSTEM_REVOCATION_KEYS
./scripts/config --enable DEBUG_INFO_NONE

# 3. Apply the Group 7 changes (see each branch's patch + README)
#    EXTRAVERSION = -G7-jugaros in the top-level Makefile

# 4. Build and install
make -j4
sudo make modules_install install

# 5. Reboot, pick 6.12.121-G7-jugaros in GRUB (Advanced options), then verify
uname -r
sudo dmesg | grep JugarOS
./g7_test
cat /proc/schedinfo_g7
sudo cat /proc/memstat_g7
ls -l /dev/group7
```

Each branch carries its own detailed README, `BUILDLOG.md`, patch file, `test_log.txt`
and screenshots for its part.

## 📂 Repository Guide

```text
JugarOS/
├── part1-syscalls   Kernel build, boot banner, syscalls 463/464/465, g7_test
├── part2-scheduler  RR_TIMESLICE 200 ms, schedinfo module, schedtest
├── part3-memory     memstat module, memtest, acceptance evidence
└── driver           group_dev character driver, devtest
```

Only changed kernel files, module sources and test programs are committed — never the
whole kernel tree. That keeps the repository small enough to actually read in a viva.

## 🎓 Academic Note

This is a university lab project, built to be explained and modified live by each member
in the viva. AI assistance was used during development and is declared honestly in each
branch's `BUILDLOG.md`, as the project instructions require. All test outputs and
screenshots in this repository are real results from the running JugarOS kernel.

<div align="center">

**JugarOS — Group 7 · 242816 · 242789 · 242768 · 242714**

*Built from source. Booted for real. `6.12.121-G7-jugaros`*

</div>
