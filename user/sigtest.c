static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static volatile long got_signal = 0;
static void handler(long sig) {
    got_signal = sig;
    print("sigtest: handler caught SIGUSR1\n");
}

void _start(void) {
    long pid = syscall3(57, 0, 0, 0);
    if (pid == 0) {
        long act[4] = {(long)handler, 0, 0, 0};
        syscall3(13, 10, (long)act, 0);
        print("sigtest: child waiting\n");
        syscall3(35, 500, 0, 0);
        if (got_signal == 10) print("sigtest: child resumed after signal\n");
        syscall3(60, 3, 0, 0);
    }
    syscall3(35, 50, 0, 0);
    syscall3(62, pid, 10, 0);
    long status = 0;
    syscall3(61, -1, (long)&status, 0);
    print("sigtest: parent done\n");
    /* execve demo in parent */
    char *argv[] = {"bin/echoargs", "halo", "dari", "execve", 0};
    char *envp[] = {"USER=blood", 0};
    syscall3(59, (long)"/bin/echoargs", (long)argv, (long)envp);
    print("sigtest: execve FAILED\n");
    syscall3(60, 1, 0, 0);
    for (;;) { }
}
