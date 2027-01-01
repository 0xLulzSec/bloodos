static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static long counter = 41;

void _start(void) {
    print("forktest: before fork\n");
    long pid = syscall3(57, 0, 0, 0);
    if (pid == 0) {
        counter += 1;
        char buf[32] = "child: counter=";
        buf[15] = '0' + (char)((counter / 10) % 10);
        buf[16] = '0' + (char)(counter % 10);
        buf[17] = '\n'; buf[18] = 0;
        print(buf);
        syscall3(60, 7, 0, 0);
    } else {
        long status = 0;
        long waited = syscall3(61, -1, (long)&status, 0);
        char buf[64];
        const char *pre = "parent: waited=";
        unsigned long n = 0;
        while (pre[n]) { buf[n] = pre[n]; n++; }
        buf[n++] = '0' + (char)((waited / 100) % 10);
        buf[n++] = '0' + (char)((waited / 10) % 10);
        buf[n++] = '0' + (char)(waited % 10);
        const char *mid = " status=";
        unsigned long m = 0;
        while (mid[m]) { buf[n++] = mid[m]; m++; }
        buf[n++] = '0' + (char)(((status >> 8) / 10) % 10);
        buf[n++] = '0' + (char)((status >> 8) % 10);
        const char *mid2 = " counter=";
        m = 0;
        while (mid2[m]) { buf[n++] = mid2[m]; m++; }
        buf[n++] = '0' + (char)((counter / 10) % 10);
        buf[n++] = '0' + (char)(counter % 10);
        buf[n++] = '\n';
        buf[n] = 0;
        print(buf);
        syscall3(60, 0, 0, 0);
    }
    for (;;) { }
}
