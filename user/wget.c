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
    (void)sp;
    long fd = syscall3(41, 2, 1, 0);
    if (fd < 0) { print("wget: socket failed\n"); syscall3(60, 1, 0, 0); }
    unsigned char addr[16] = {0};
    addr[0] = 2;                 /* AF_INET */
    addr[2] = 18082 >> 8;        /* port be */
    addr[3] = 18082 & 0xFF;
    addr[4] = 10; addr[5] = 0; addr[6] = 2; addr[7] = 2;  /* host */
    long r = syscall3(42, fd, (long)addr, 16);
    if (r < 0) { print("wget: connect failed\n"); syscall3(60, 1, 0, 0); }
    print("wget: connected 10.0.2.2:18082\n");
    const char *req = "GET / HTTP/1.0\r\nHost: host\r\n\r\n";
    syscall3(1, fd, (long)req, (long)slen(req));
    char buf[512];
    long n;
    while ((n = syscall3(0, fd, (long)buf, 512)) > 0)
        syscall3(1, 1, (long)buf, n);
    print("\nwget: done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
