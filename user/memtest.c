static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static void print_hex(unsigned long v) {
    char buf[19] = "0x0000000000000000";
    for (int i = 17; i >= 2; i--) {
        int d = v & 0xF;
        buf[i] = d < 10 ? '0' + d : 'a' + d - 10;
        v >>= 4;
    }
    print(buf);
}
static volatile long counter = 41;
void start_main(long *sp);
__attribute__((naked)) void _start(void) { __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n"); }
void start_main(long *sp) {
    (void)sp;
    long brk0 = syscall3(12, 0, 0, 0);
    print("memtest brk0="); print_hex(brk0); print("\n");
    long brk1 = syscall3(12, brk0 + 8192, 0, 0);
    char *heap = (char *)brk0;
    heap[0] = 'B'; heap[4096] = 'R'; heap[8191] = 'K';
    print("memtest brk grow="); print_hex(brk1);
    print(heap[0] == 'B' && heap[4096] == 'R' && heap[8191] == 'K' ? " heap OK\n" : " heap FAIL\n");
    char *map = (char *)syscall3(9, 0, 12288, 3);
    print("memtest mmap="); print_hex((unsigned long)map);
    map[0] = 'M'; map[12287] = 'P';
    print(map[0] == 'M' && map[12287] == 'P' ? " mmap OK\n" : " mmap FAIL\n");
    syscall3(11, (long)map, 12288, 0);
    print("memtest munmap done\n");
    long pid = syscall3(57, 0, 0, 0);
    if (pid == 0) {
        counter = 42;              /* COW write fault copies page */
        heap[0] = 'C';
        print(counter == 42 && heap[0] == 'C' ? "memtest child COW OK\n" : "memtest child FAIL\n");
        syscall3(60, 7, 0, 0);
    }
    long st = 0;
    syscall3(61, -1, (long)&st, 0);
    print(counter == 41 && heap[0] == 'B' ? "memtest parent COW isolated OK\n" : "memtest parent FAIL\n");
    syscall3(12, brk0, 0, 0);
    print("memtest done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
