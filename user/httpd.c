static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }

void _start(void) {
    long sock = syscall3(41, 2, 1, 0);
    unsigned char addr[16] = {0};
    addr[0] = 2;                 /* AF_INET */
    addr[2] = (8080 >> 8) & 0xFF;
    addr[3] = 8080 & 0xFF;
    syscall3(49, sock, (long)addr, 16);
    syscall3(50, sock, 1, 0);
    print("httpd: listening on 8080\n");
    for (int i = 0; i < 3; i++) {
        long conn = syscall3(43, sock, 0, 0);
        print("httpd: accepted\n");
        char buf[512];
        long n = syscall3(0, conn, (long)buf, 511);
        (void)n;
        print("httpd: request bytes received\n");
        const char *resp = "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nHalo dari BloodOS ring 3!\n";
        syscall3(1, conn, (long)resp, (long)slen(resp));
        syscall3(3, conn, 0, 0);
    }
    print("httpd: done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
