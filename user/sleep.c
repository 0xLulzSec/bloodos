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
    char **argv = (char **)(sp + 1);
    long secs = 5;
    if (argc > 1) {
        secs = 0;
        for (int i = 0; argv[1][i]; i++) secs = secs * 10 + (argv[1][i] - '0');
    }
    print("sleep: start\n");
    syscall3(35, secs * 100, 0, 0);
    print("sleep: done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
