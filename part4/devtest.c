#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <errno.h>

#define DEVICE_PATH "/dev/group7"
#define GROUP7_IOCTL_MAGIC 'G'
#define GROUP7_IOCTL_CLEAR _IO(GROUP7_IOCTL_MAGIC, 1)

static void check_result(const char *operation, ssize_t result)
{
    if (result < 0) {
        perror(operation);
        exit(EXIT_FAILURE);
    }
}

static void concurrent_writer(int id)
{
    int fd = open(DEVICE_PATH, O_WRONLY);
    char message[64];
    int i;

    if (fd < 0) {
        perror("child open");
        _exit(EXIT_FAILURE);
    }

    for (i = 0; i < 10; i++) {
        int length = snprintf(message, sizeof(message),
                              "Process %d message %d\n", id, i);

        if (write(fd, message, length) != length) {
            perror("child write");
            close(fd);
            _exit(EXIT_FAILURE);
        }
    }

    close(fd);
    _exit(EXIT_SUCCESS);
}

int main(void)
{
    int fd;
    char buffer[256];
    ssize_t result;
    long cleared;
    pid_t first;
    pid_t second;
    int status;

    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("open /dev/group7");
        return EXIT_FAILURE;
    }

    printf("[TEST 1] Device opened successfully.\n");

    result = write(fd, "Hello JugarOS!", 14);
    check_result("write", result);
    printf("[TEST 2] Wrote %zd bytes.\n", result);

    result = read(fd, buffer, sizeof(buffer) - 1);
    check_result("read", result);
    buffer[result] = '\0';
    printf("[TEST 3] Read: %s\n", buffer);

    result = write(fd, "Clear test data", 15);
    check_result("write before ioctl", result);

    cleared = ioctl(fd, GROUP7_IOCTL_CLEAR);
    if (cleared < 0) {
        perror("ioctl clear");
        close(fd);
        return EXIT_FAILURE;
    }

    printf("[TEST 4] ioctl cleared %ld bytes.\n", cleared);

    close(fd);

    printf("[TEST 5] Starting two concurrent writer processes.\n");

    first = fork();
    if (first < 0) {
        perror("fork first");
        return EXIT_FAILURE;
    }
    if (first == 0)
        concurrent_writer(1);

    second = fork();
    if (second < 0) {
        perror("fork second");
        waitpid(first, NULL, 0);
        return EXIT_FAILURE;
    }
    if (second == 0)
        concurrent_writer(2);

    waitpid(first, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "First writer failed.\n");
        return EXIT_FAILURE;
    }

    waitpid(second, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "Second writer failed.\n");
        return EXIT_FAILURE;
    }

    printf("[TEST 6] Both writer processes completed.\n");

fd = open(DEVICE_PATH, O_RDONLY | O_NONBLOCK);
if (fd < 0) {
    perror("reopen device");
    return EXIT_FAILURE;
}

while ((result = read(fd, buffer, sizeof(buffer) - 1)) > 0) {
    buffer[result] = '\0';
    printf("%s", buffer);
}

if (result < 0 && errno != EAGAIN) {
    perror("read messages");
    close(fd);
    return EXIT_FAILURE;
}

close(fd);

    printf("\nAll tests completed.\n");
    return EXIT_SUCCESS;
}
