#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <linux/reboot.h>

int main(int argc, char **argv) {
    const char *mode = (argc >= 2) ? argv[1] : "recovery";
    if (strcmp(mode, "recovery") == 0) {
        int fd = open("/dev/mmcblk0p14", O_WRONLY);
        if (fd >= 0) {
            char bcb[64];
            memset(bcb, 0, sizeof(bcb));
            snprintf(bcb, sizeof(bcb), "boot-recovery");
            write(fd, bcb, sizeof(bcb));
            fsync(fd);
            close(fd);
        }
    }
    sync();
    syscall(SYS_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2,
            LINUX_REBOOT_CMD_RESTART2, mode);
    perror("reboot");
    return 1;
}
