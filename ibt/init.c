// Runs as PID 1 behind ksuinit: goes through the system calls KernelSU hooks, then says how it went.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <unistd.h>

static void say(const char *f, ...)
{
    char b[256];
    int n = snprintf(b, sizeof(b), "<2>IBTTEST: "), fd;
    va_list a;
    va_start(a, f);
    n += vsnprintf(b + n, sizeof(b) - n, f, a);
    va_end(a);
    mknod("/kmsg.test", S_IFCHR | 0600, makedev(1, 11));
    fd = open("/kmsg.test", O_WRONLY);
    write(fd, b, n);
    close(fd);
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        say("child exec ok uid=%d", getuid());
        return 7;
    }
    char b[65536];
    struct stat st;
    int fd, n, status, i;
    say("init.real is running");
    mkdir("/proc", 0755);
    mount("proc", "/proc", "proc", 0, 0);
    fd = open("/proc/cpuinfo", O_RDONLY);
    n = read(fd, b, sizeof(b) - 1);
    b[n < 0 ? 0 : n] = 0;
    say("cpu flag ibt: %s", strstr(b, " ibt") ? "yes" : "no");
    close(fd);
    fd = open("/proc/modules", O_RDONLY);
    n = read(fd, b, sizeof(b) - 1);
    b[n < 0 ? 0 : n] = 0;
    say("kernelsu in /proc/modules: %s", strstr(b, "kernelsu") ? "yes" : "no");
    for (i = 0; i < 50; i++) {
        pid_t p = fork();
        if (!p) {
            int r1 = syscall(SYS_newfstatat, AT_FDCWD, "/init.real", &st, 0);
            int r2 = syscall(SYS_faccessat, AT_FDCWD, "/init.real", R_OK, 0);
            int r3 = syscall(SYS_setresuid, 2000, 2000, 2000);
            if (r1 || r2 || r3)
                say("syscalls failed %d %d %d errno %d", r1, r2, r3, errno);
            if (i & 1)
                execl("/init.real", "init.real", "child", NULL);
            else
                syscall(SYS_execveat, AT_FDCWD, "/init.real", (char *[]){"init.real", "child", NULL}, (char *[]){NULL}, 0);
            _exit(1);
        }
        waitpid(p, &status, 0);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 7) {
            say("child %d failed: status %x", i, status);
            break;
        }
    }
    say("finished %d rounds", i);
    sleep(2);
    reboot(RB_POWER_OFF);
    return 0;
}
