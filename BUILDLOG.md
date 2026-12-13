# BUILDLOG — JugarOS (Group 7, Part 1: Kernel Build & System Calls)

- **Course:** OS Lab Final Semester Project (45 Marks)
- **Instructor:** Ma'am Mustafshira Fatima
- **Group:** G=7 (`-G7-jugaros`)
- **Roll Numbers:** 242816 (Part 1), 242789, 242768, 242714
- **Kernel Target:** Linux `6.12.121` longterm (`https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.12.121.tar.xz`)
- **Host OS:** Windows (`e:\OS PROJECT`), VMware Workstation

---

## Background: Previous Build Failure & Disk-Space Lesson
- A previous attempt built the kernel using Ubuntu's full kernel config (`cp /boot/config-$(uname -r) .config` + `make olddefconfig`), which compiled thousands of unnecessary drivers and debug symbols, growing the VM to **44.5 GB** and filling the Windows `C:` drive to **0 bytes**, forcing the VM to be deleted.
- **Fix for this build:**
  1. Store the VM only on external SSD `E:\JugarOS-VM` (40 GB split sparse disk).
  2. Use `make localmodconfig` so only drivers currently loaded in the VM are compiled.
  3. Disable debug info (`CONFIG_DEBUG_INFO_NONE`) and signing keys (`CONFIG_SYSTEM_TRUSTED_KEYS`, `CONFIG_SYSTEM_REVOCATION_KEYS`) to keep disk usage small.
  4. Monitor `E:` free space (stop if below 12 GB) and Ubuntu `/` free space before and during build/install.

---

## Stage 0 — Environment & Disk Check
- Checked drives: `C:` had `43.17 GB` free, `E:` had `49.01 GB` free.
- Verified Ubuntu ISO: `e:\OS PROJECT\ubuntu-26.04.1-desktop-amd64.iso` (`6.04 GB`).
- Verified VMware Workstation at `E:\Operating system\Vmware data\VMWARE SETUP FILES\`.

## Stage 1 — VM Creation (`E:\JugarOS-VM`)
- Created 40 GB split sparse virtual disk:
  ```powershell
  vmware-vdiskmanager.exe -c -s 40GB -a lsilogic -t 1 "E:\JugarOS-VM\JugarOS.vmdk"
  ```
- Created `E:\JugarOS-VM\JugarOS.vmx` with:
  - 4 GB RAM (`memsize = "4096"`), 4 CPUs (`numvcpus = "4"`), NAT networking, EFI firmware, and `ubuntu-26.04.1-desktop-amd64.iso` attached.
- **Error:** VMware Workstation `17.0.0 build-20800274` rejected `virtualHW.version = "21"` as incompatible.
- **Fix:** Updated `virtualHW.version = "20"` in `E:\JugarOS-VM\JugarOS.vmx`.
- Installed Ubuntu 26.04.1 LTS (`jugaros` / `JugarOs`, no encryption, password at login).
- **Quirk on restart:** Live ISO showed `SQUASHFS error: Failed to read block` after ejecting medium; powered off VM and set `ide1:0.present = "FALSE"` / `ide1:0.startConnected = "FALSE"` in `JugarOS.vmx` to boot from virtual disk.
- **Networking/SSH:** `VMware Network Adapter VMnet8` was `Not Present` on Windows host, so configured NAT Port Forwarding (`127.0.0.1:2222 -> 192.168.177.133:22`) in VMware Virtual Network Editor (`VMnet8`).
- Verified SSH access to `jugaros@127.0.0.1:2222` (`JugarOs`, stock kernel `7.0.0-48-generic`, Ubuntu `/` `26G` free, `E:` `42.55 GB` free).

## Stage 2 — Build Tools & VMware Snapshot
- Installed packages in Ubuntu: `build-essential libncurses-dev bison flex libssl-dev libelf-dev bc dwarves git gawk open-vm-tools open-vm-tools-desktop`.
- Verified `gcc`, `make`, `gawk`, `git`, `flex`, `bison`, `bc`, `pahole`.
- Took VMware snapshot: **"Clean Ubuntu before kernel build"**.

## Stage 3 — Kernel 6.12.121 Download & Small Config
- Downloaded and extracted `https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.12.121.tar.xz` to `~/linux-6.12.121`.
- Configured small kernel:
  - `yes "" | make localmodconfig`
  - Disabled signing keys (`CONFIG_SYSTEM_TRUSTED_KEYS=""`, `CONFIG_SYSTEM_REVOCATION_KEYS=""`)
  - Disabled debug info (`CONFIG_DEBUG_INFO_NONE=y`)
  - Verified essential VM/boot drivers: `CONFIG_BLK_DEV_SD=y`, `CONFIG_FUSION=y`, `CONFIG_E1000=m`, `CONFIG_EXT4_FS=y`.
- Updated top-level `Makefile`: `EXTRAVERSION = -G7-jugaros`.

## Stage 4 — Boot Banner, 3 System Calls & Test Program
- Added boot banner in `init/main.c` after `linux_banner`:
  `pr_info("JugarOS - Group 7 - Roll Nos: 242816, 242789, 242768, 242714\n");`
- Verified `462` is `mseal` and `463`, `464`, `465` are free in `arch/x86/entry/syscalls/syscall_64.tbl`; added `g7_procinfo` (463), `g7_info` (464), `g7_procinfo_pid` (465).
- Added forward declarations (`struct g7_procinfo;`, `struct g7_groupinfo;`) and prototypes to `include/linux/syscalls.h`.
- Implemented `kernel/g7_syscalls.c` (using `__task_cred(task)->uid`/`gid` and `copy_to_user`, returning `-EFAULT`, `-EINVAL`, `-ESRCH` as specified) and added `g7_syscalls.o` to `obj-y` in `kernel/Makefile`.
- Created and compiled `~/g7_test.c` (`gcc -Wall -Wextra -o ~/g7_test ~/g7_test.c` — 0 warnings).
- Pre-build disk check: Ubuntu `/` `24G` free, `E:` `37.19 GB` free.

## Stage 5 — Kernel Build (`make -j4`) & Install
- Built kernel with `make -j4 > ~/build.log 2>&1` (completed in `26m58s`, exit `0`).
- Verified `arch/x86/boot/bzImage` (`14M`) and `kernel/g7_syscalls.o` (`15K`, compiled cleanly).
- Post-build disk check: Ubuntu `/` `23G` free (`38%` used), `E:` `36.28 GB` free.
- Installed kernel & modules:
  `sudo make modules_install install`
- Updated `/etc/default/grub` (`GRUB_TIMEOUT_STYLE=menu`, `GRUB_TIMEOUT=10`) and ran `sudo update-grub`, keeping stock `7.0.0-48-generic` as fallback.
- Rebooted and selected `Advanced options for Ubuntu -> Ubuntu, with Linux 6.12.121-G7-jugaros`.

## Stage 6 — Real Verification Results (`test_log.txt`)
- `uname -r`: `6.12.121-G7-jugaros`
- `journalctl -k -b | grep JugarOS`: `JugarOS - Group 7 - Roll Nos: 242816, 242789, 242768, 242714`
- `./g7_test`:
  - `[1] g7_procinfo(self)` -> `ret=0`, `PID=4477 PPID=4472 UID=1000 GID=1000 COMM=g7_test NICE=0`
  - `[2] g7_info()` -> `ret=0`, `OS=JugarOS Group=7 TimeSlice=200ms MemThresh=80MB DevBuf=4KB`
  - `[3] g7_procinfo_pid(1)` -> `ret=0`, `PID=1 PPID=0 UID=0 GID=0 COMM=systemd NICE=0`
  - `[4] g7_procinfo_pid(0)` -> `ret=-1 errno=22 (Invalid argument)` (`-EINVAL`)
  - `[5] g7_procinfo_pid(999999)` -> `ret=-1 errno=3 (No such process)` (`-ESRCH`)
  - `[6] g7_procinfo(NULL)` -> `ret=-1 errno=14 (Bad address)` (`-EFAULT`)
  - `[7] g7_info(NULL)` -> `ret=-1 errno=14 (Bad address)` (`-EFAULT`)
  - `[8] g7_procinfo_pid(1, NULL)` -> `ret=-1 errno=14 (Bad address)` (`-EFAULT`)
- Post-install disk check: Ubuntu `/` `23G` free (`38%` used), `E:` `35.83 GB` free.

---

## AI-Use Declaration
- **VM setup & troubleshooting:** Used AI assistance to configure `E:\JugarOS-VM\JugarOS.vmx` (adjusting `virtualHW.version = "20"` for VMware 17.0.0), set up NAT port forwarding for SSH (`127.0.0.1:2222`), and monitor disk space so `E:` stayed well above 12 GB.
- **Kernel configuration & build:** Used AI assistance to automate `make localmodconfig`, disable debug symbols (`CONFIG_DEBUG_INFO_NONE=y`) and signing keys, and capture real build/boot logs.
- **Code & testing:** Used AI assistance to draft `kernel/g7_syscalls.c`, wire `syscall_64.tbl`/`syscalls.h`/`kernel/Makefile`, write `g7_test.c`, and generate `part1.patch` and documentation (`BUILDLOG.md`, `README.md`). All code was compiled, booted, and verified live on `6.12.121-G7-jugaros`, and is understood for viva defense.

---

## Part 2 — Process Scheduler (Member 2: Waleed Abdullah, Roll No. 242789)
- **Target `SCHED_RR` time slice (G=7):** `((7 mod 4) + 1) * 50 ms = 200 ms` (`(200 * HZ / 1000)` in `include/linux/sched/rt.h`, with `CONFIG_HZ=1000`).
- **Created `~/part2/schedinfo.c` + `Makefile`:** Loadable kernel module creating `/proc/schedinfo_g7` (listing PID, NAME, NICE, POLICY, NVCSW, NIVCSW, TOTAL_CSW) with bonus filter module parameters (`filter_policy`, `min_nice`, `max_nice`).
- **Created `~/part2/schedtest.c`:** Forks CPU-bound workers pinned to CPU 0 (`SCHED_OTHER` with nice `0, 5, 10` and `SCHED_RR` with priorities `20, 20, 10`) and reports CPU time, CPU share %, and context switches.
- **Captured Before (`100.00 ms`) baseline** in `~/part2/schedtest_before.txt` on `6.12.121-G7-jugaros #1`.
- **Updated `include/linux/sched/rt.h`:** Changed `RR_TIMESLICE` from `(100 * HZ / 1000)` to `(200 * HZ / 1000)` and ran incremental `make -j4` (`20m48s`, exit `0`, `bzImage #2`).
- **Rebuilt `schedinfo.ko`** against `#2` (`vermagic: 6.12.121-G7-jugaros`), ran `sudo make modules_install install`, set `GRUB_DEFAULT="Advanced options for Ubuntu>Ubuntu, with Linux 6.12.121-G7-jugaros"`, and ran `sudo update-grub`.
- **Verified on `6.12.121-G7-jugaros #2`:**
  - Part 1 (`JugarOS` boot banner + `./g7_test`) still passes 100%.
  - `schedtest` After (`200.00 ms`): `RR prio=20` involuntary context switches dropped from `12` & `21` (`100 ms`) to `2` & `1` (`200 ms`).
  - `insmod schedinfo.ko` created `/proc/schedinfo_g7`; verified `min_nice=-20 max_nice=-1` filtering.
  - Disk space after Part 2: Ubuntu `/` `23G` free (`38%` used), `E:` `34.66 GB` free.
