static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }

void start_main(long *sp);
__attribute__((naked)) void _start(void) {
    __asm__ volatile("mov %rsp, %rdi\ncall start_main\n");
}
void start_main(long *sp) {
    long argc = sp[0];
    char **argv = (char **)&sp[1];
    char **envp = &argv[argc + 1];
    print("echoargs argc=");
    char digit[3] = {'0' + (char)(argc % 10), '\n', 0};
    print(digit);
    for (long i = 0; i < argc; i++) {
        print("argv: ");
        print(argv[i]);
        print("\n");
    }
    for (long i = 0; envp[i]; i++) {
        print("envp: ");
        print(envp[i]);
        print("\n");
    }
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
