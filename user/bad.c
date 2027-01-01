/* Deliberately touches kernel memory from ring 3; kernel must kill only us. */
static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
void _start(void) {
    const char *msg = "bad: trying to write kernel memory...\n";
    unsigned long n = 0; while (msg[n]) n++;
    syscall3(1, 1, (long)msg, (long)n);
    *(volatile char *)0x101000 = 1;
    const char *msg2 = "bad: NOT killed?!\n";
    n = 0; while (msg2[n]) n++;
    syscall3(1, 1, (long)msg2, (long)n);
    syscall3(60, 1, 0, 0);
    for (;;) { }
}
