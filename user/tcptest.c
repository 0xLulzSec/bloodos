static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static long connect_host(long fd) {
    unsigned char addr[16] = {0};
    addr[0] = 2;
    addr[2] = 18083 >> 8; addr[3] = 18083 & 0xFF;
    addr[4] = 10; addr[5] = 0; addr[6] = 2; addr[7] = 2;
    return syscall3(42, fd, (long)addr, 16);
}
void start_main(long *sp);
__attribute__((naked)) void _start(void) { __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n"); }
void start_main(long *sp) {
    (void)sp;
    long a = syscall3(41, 2, 1, 0);
    long b = syscall3(41, 2, 1, 0);
    if (connect_host(a) < 0) { print("tcptest connect A FAIL\n"); syscall3(60, 1, 0, 0); }
    print("tcptest connected A\n");
    if (connect_host(b) < 0) { print("tcptest connect B FAIL\n"); syscall3(60, 1, 0, 0); }
    print("tcptest connected B (2 conns alive)\n");
    const char *ma = "PING-A\n", *mb = "PING-B\n";
    syscall3(1, a, (long)ma, (long)slen(ma));
    syscall3(1, b, (long)mb, (long)slen(mb));
    char bufa[64] = {0}, bufb[64] = {0};
    long na = syscall3(0, a, (long)bufa, 63);
    long nb = syscall3(0, b, (long)bufb, 63);
    print("tcptest A got: "); if (na > 0) syscall3(1, 1, (long)bufa, na);
    print("tcptest B got: "); if (nb > 0) syscall3(1, 1, (long)bufb, nb);
    int ok = na >= 6 && nb >= 6 && bufa[5] == 'A' && bufb[5] == 'B';
    print(ok ? "tcptest multi OK\n" : "tcptest multi FAIL\n");
    syscall3(3, a, 0, 0);
    syscall3(3, b, 0, 0);
    syscall3(60, ok ? 0 : 1, 0, 0);
    for (;;) { }
}
