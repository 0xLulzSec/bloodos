static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }

void _start(void) {
    long fd = syscall3(2, (long)"/etc/hello.txt", 0, 0);
    char buf[128];
    long n = syscall3(0, fd, (long)buf, 127);
    print("pipetest open/read: ");
    if (n > 0) syscall3(1, 1, (long)buf, n);
    syscall3(3, fd, 0, 0);

    int fds[2];
    syscall3(22, (long)fds, 0, 0);
    long pid = syscall3(57, 0, 0, 0);
    if (pid == 0) {
        syscall3(3, fds[0], 0, 0);
        const char *msg = "pipe: halo dari child\n";
        syscall3(1, fds[1], (long)msg, (long)slen(msg));
        syscall3(3, fds[1], 0, 0);
        syscall3(60, 0, 0, 0);
    }
    syscall3(3, fds[1], 0, 0);
    n = syscall3(0, fds[0], (long)buf, 127);
    print("pipetest parent read: ");
    if (n > 0) syscall3(1, 1, (long)buf, n);
    long status = 0;
    syscall3(61, -1, (long)&status, 0);
    print("pipetest done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
