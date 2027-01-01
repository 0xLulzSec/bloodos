/* BloodOS /init: first ring-3 user program, Linux-style syscalls via int 0x80.
 * write=1, getpid=39, sleep(ticks)=35, exit=60. */
static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }

void _start(void) {
    print("init: hello from ring 3\n");
    long pid = syscall3(39, 0, 0, 0);
    char buf[32] = "init: pid=";
    buf[10] = '0' + (char)((pid / 100) % 10);
    buf[11] = '0' + (char)((pid / 10) % 10);
    buf[12] = '0' + (char)(pid % 10);
    buf[13] = '\n';
    buf[14] = 0;
    print(buf);
    syscall3(35, 100, 0, 0); /* sleep 1s */
    print("init: woke up, exiting 42\n");
    syscall3(60, 42, 0, 0);
    for (;;) { }
}
