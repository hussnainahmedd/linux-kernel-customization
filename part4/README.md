# Part 4 — Device Driver and I/O

## JugarOS — Group 7

### 1. Overview

This part implements a Linux character device driver named `group7`.

The driver creates `/dev/group7` and allows user-space programs to communicate with it through read, write, and IOCTL operations.

### 2. Project Files

| File | Description |
|---|---|
| group_dev.c | Kernel character device driver |
| devtest.c | User-space testing program |
| Makefile | Kernel module build instructions |
| .gitignore | Excludes generated build files |

### 3. Driver Features

- Character device registration using a dynamically allocated device number.
- Device node creation at `/dev/group7`.
- Read operation to retrieve buffered data.
- Write operation using a 4096-byte buffer.
- IOCTL command to clear the buffer.
- Mutex synchronization for shared buffer access.
- Wait queue for blocking reads.
- Non-blocking reads returning EAGAIN when the buffer is empty.
- Support for concurrent user-space processes.

### 4. IOCTL Command

The driver defines `GROUP7_IOCTL_CLEAR`.

It clears the device buffer and returns the number of bytes present before clearing.

### 5. Build Instructions

Run inside the part4 directory:

    make

### 6. Load the Driver

    sudo insmod group_dev.ko
    ls -l /dev/group7

For testing, grant temporary device access:

    sudo chmod 666 /dev/group7

### 7. Compile and Run Tests

    gcc -Wall -Wextra -O2 -o devtest devtest.c
    ./devtest

### 8. Test Results

All six tests passed on the custom kernel `6.12.121-G7-jugaros`.

| Test | Result |
|---|---|
| Device open | Passed |
| Write 14 bytes | Passed |
| Read back data | Passed |
| IOCTL cleared 15 bytes | Passed |
| Two concurrent writers | Passed |
| Retrieve 20 messages | Passed |

### 9. Unload the Driver

    sudo rmmod group_dev

### 10. Clean Build Files

    make clean

### Kernel Version

Linux 6.12.121-G7-jugaros
