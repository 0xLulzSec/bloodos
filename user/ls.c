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
    const char *dir = argc > 1 ? argv[1] : ".";
    long fd = syscall3(2, (long)dir, 0, 0);
    if (fd < 0) { print("ls: cannot open\n"); syscall3(60, 1, 0, 0); }
    char buf[1024];
    for (;;) {
        long n = syscall3(217, fd, (long)buf, 1024);
        if (n <= 0) break;
        long off = 0;
        while (off < n) {
            unsigned short reclen = *(unsigned short *)(buf + off + 16);
            unsigned char type = (unsigned char)buf[off + 18];
            print(buf + off + 19);
            if (type == 4) print("/");
            print("\n");
            if (reclen == 0) break;
            off += reclen;
        }
    }
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
