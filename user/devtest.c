static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static void print_dec(long v) {
    char buf[24]; int i = 23; buf[i] = 0;
    if (v == 0) buf[--i] = '0';
    int neg = v < 0; if (neg) v = -v;
    while (v > 0) { buf[--i] = '0' + v % 10; v /= 10; }
    if (neg) buf[--i] = '-';
    print(buf + i);
}
void start_main(long *sp);
__attribute__((naked)) void _start(void) { __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n"); }
void start_main(long *sp) {
    (void)sp;
    char buf[64];
    long fd = syscall3(2, (long)"/dev/null", 0, 0);
    long r = syscall3(0, fd, (long)buf, 64);
    long w = syscall3(1, fd, (long)"x", 1);
    print("devtest null read="); print_dec(r); print(" write="); print_dec(w);
    print(r == 0 && w == 1 ? " OK\n" : " FAIL\n");
    syscall3(3, fd, 0, 0);
    fd = syscall3(2, (long)"/dev/zero", 0, 0);
    for (int i = 0; i < 64; i++) buf[i] = 0x55;
    r = syscall3(0, fd, (long)buf, 64);
    int ok = r == 64;
    for (int i = 0; i < 64; i++) if (buf[i] != 0) ok = 0;
    print(ok ? "devtest zero OK\n" : "devtest zero FAIL\n");
    /* dup */
    long fd2 = syscall3(32, fd, 0, 0);
    print("devtest dup fd="); print_dec(fd); print(" -> "); print_dec(fd2);
    print(fd2 > fd ? " OK\n" : " FAIL\n");
    long fd3 = syscall3(72, fd, 0, 10); /* fcntl F_DUPFD min 10 */
    print("devtest fcntl dupfd10="); print_dec(fd3);
    print(fd3 >= 10 ? " OK\n" : " FAIL\n");
    syscall3(3, fd, 0, 0); syscall3(3, fd2, 0, 0); syscall3(3, fd3, 0, 0);
    fd = syscall3(2, (long)"/dev/full", 0, 0);
    w = syscall3(1, fd, (long)"x", 1);
    print("devtest full write="); print_dec(w);
    print(w == -28 ? " ENOSPC OK\n" : " FAIL\n");
    syscall3(3, fd, 0, 0);
    fd = syscall3(2, (long)"/dev/urandom", 0, 0);
    unsigned char rb[16];
    r = syscall3(0, fd, (long)rb, 16);
    print("devtest urandom n="); print_dec(r); print(r == 16 ? " OK\n" : " FAIL\n");
    syscall3(3, fd, 0, 0);
    /* lseek */
    fd = syscall3(2, (long)"/etc/hello.txt", 0, 0);
    long pos = syscall3(8, fd, 5, 0);
    r = syscall3(0, fd, (long)buf, 4);
    buf[4] = 0;
    print("devtest lseek pos="); print_dec(pos); print(" read="); print(buf); print("\n");
    syscall3(3, fd, 0, 0);
    print("devtest done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
