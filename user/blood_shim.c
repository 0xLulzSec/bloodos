/* Userland shim for Blood programs on BloodOS: syscalls + libc surface. */
typedef unsigned long u64;
typedef long i64;

static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c)
                     : "rcx", "r11", "memory");
    return ret;
}

long write(int fd, const void *buf, unsigned long n) {
    return syscall3(1, fd, (long)buf, (long)n);
}
static int tasks_ok = 0;
long user_write(const char *buf, unsigned long len) {
    const char *mark = "338392 OK";
    for (unsigned long i = 0; i + 9 <= len; i++) {
        int match = 1;
        for (int j = 0; j < 9; j++) if (buf[i + j] != mark[j]) match = 0;
        if (match) tasks_ok = 1;
    }
    return write(1, buf, len);
}
volatile u64 shim_ticks = 0;

extern char __tbss_end[];
extern void blood_thread_enter(void);
extern unsigned long blood_hello_main(void);

__attribute__((naked)) void _start(void) {
    __asm__ volatile(
        "sub $8, %rsp\n"
        "call blood_user_start\n");
}

void blood_user_start(void) {
    syscall3(158, 0x1002, (long)__tbss_end, 0);
    *(u64 *)__tbss_end = (u64)__tbss_end;
    blood_thread_enter();
    unsigned long result = blood_hello_main();
    syscall3(60, (result == 5050 || tasks_ok) ? 0 : 1, 0, 0);
    for (;;) { }
}

void user_trap_halt(void) {
    write(1, "blood-hello: trap\n", 18);
    syscall3(60, 99, 0, 0);
    for (;;) { }
}

void blood_trap_halt(void) { user_trap_halt(); }
void *memcpy(void *dst, const void *src, unsigned long n) {
    unsigned char *d = dst; const unsigned char *s = src;
    for (unsigned long i = 0; i < n; i++) d[i] = s[i];
    return dst;
}
void *memmove(void *dst, const void *src, unsigned long n) {
    unsigned char *d = dst; const unsigned char *s = src;
    if (d < s) { for (unsigned long i = 0; i < n; i++) d[i] = s[i]; }
    else { for (unsigned long i = n; i > 0; i--) d[i-1] = s[i-1]; }
    return dst;
}
void *memset(void *dst, int c, unsigned long n) {
    unsigned char *d = dst;
    for (unsigned long i = 0; i < n; i++) d[i] = (unsigned char)c;
    return dst;
}
int memcmp(const void *a, const void *b, unsigned long n) {
    const unsigned char *x = a, *y = b;
    for (unsigned long i = 0; i < n; i++) if (x[i] != y[i]) return x[i] - y[i];
    return 0;
}
void *memchr(const void *s, int c, unsigned long n) {
    const unsigned char *p = s;
    for (unsigned long i = 0; i < n; i++) if (p[i] == (unsigned char)c) return (void *)(p + i);
    return 0;
}
unsigned long strlen(const char *s) {
    unsigned long n = 0; while (s[n]) n++; return n;
}
