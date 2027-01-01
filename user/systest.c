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
    while (v > 0) { buf[--i] = '0' + v % 10; v /= 10; }
    print(buf + i);
}
struct statbuf { long dev, ino, nlink; unsigned mode, uid, gid; long rdev, size, blksize, blocks; long pad[9]; };
struct timespec { long sec, nsec; };
struct utsname { char sysname[65], nodename[65], release[65], version[65], machine[65], domain[65]; };
void start_main(long *sp);
__attribute__((naked)) void _start(void) { __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n"); }
void start_main(long *sp) {
    (void)sp;
    long mypid = syscall3(39, 0, 0, 0);
    struct statbuf st;
    long r = syscall3(4, (long)"/etc/hello.txt", (long)&st, 0);
    print("systest stat hello rc="); print_dec(r);
    print(" size="); print_dec(st.size);
    print((st.mode & 0170000) == 0100000 && st.size > 0 ? " file OK\n" : " file FAIL\n");
    r = syscall3(4, (long)"/bin", (long)&st, 0);
    print("systest stat bin rc="); print_dec(r);
    print((st.mode & 0170000) == 0040000 ? " dir OK\n" : " dir FAIL\n");
    r = syscall3(4, (long)"/nope.txt", (long)&st, 0);
    print(r == -2 ? "systest stat missing ENOENT OK\n" : "systest stat missing FAIL\n");
    long fd = syscall3(2, (long)"/etc/hello.txt", 0, 0);
    r = syscall3(5, fd, (long)&st, 0);
    print("systest fstat fd="); print_dec(fd); print(" size="); print_dec(st.size);
    print(r == 0 && st.size > 0 ? " OK\n" : " FAIL\n");
    syscall3(3, fd, 0, 0);
    struct utsname un;
    syscall3(63, (long)&un, 0, 0);
    print("systest uname "); print(un.sysname); print(" "); print(un.machine); print("\n");
    struct timespec t0, t1;
    syscall3(228, 1, (long)&t0, 0);
    syscall3(35, 50, 0, 0); /* sleep 50 ticks */
    syscall3(228, 1, (long)&t1, 0);
    long diff_ms = (t1.sec - t0.sec) * 1000 + (t1.nsec - t0.nsec) / 1000000;
    print("systest clock diff_ms="); print_dec(diff_ms);
    print(diff_ms >= 400 && diff_ms <= 2000 ? " OK\n" : " FAIL\n");
    long pid = syscall3(57, 0, 0, 0);
    if (pid == 0) {
        long ppid = syscall3(110, 0, 0, 0);
        print("systest child ppid="); print_dec(ppid);
        print(ppid == mypid ? " OK\n" : " FAIL\n");
        syscall3(60, ppid == mypid ? 0 : 1, 0, 0);
    }
    long status = 0;
    syscall3(61, -1, (long)&status, 0);
    print("systest done\n");
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
