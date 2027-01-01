static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
void start_main(long *sp);
__attribute__((naked)) void _start(void) { __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n"); }
void start_main(long *sp) {
    long argc = sp[0];
    char **argv = (char **)&sp[1];
    char buf[512];
    if (argc < 2) {
        long n;
        while ((n = syscall3(0, 0, (long)buf, 512)) > 0)
            syscall3(1, 1, (long)buf, n);
        syscall3(60, 0, 0, 0);
    }
    for (long i = 1; i < argc; i++) {
        long fd = syscall3(2, (long)argv[i], 0, 0);
        if (fd < 0) { print("cat: "); print(argv[i]); print(": no such file\n"); continue; }
        long n;
        while ((n = syscall3(0, fd, (long)buf, 512)) > 0)
            syscall3(1, 1, (long)buf, n);
        syscall3(3, fd, 0, 0);
    }
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
