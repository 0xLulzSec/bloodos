/* Kernel heap allocator + hosted-libc surface the Blood runtime expects.
 *
 * Blood heap types (Vec/str/Map) call std.rt.buf_* in the staticlib, which
 * bottom out in malloc/mmap. This file provides a free-list allocator over
 * a 32 MiB heap region (linker __heap_start..__heap_end) and minimal
 * freestanding versions of the libc symbols the runtime references.
 * Anything that would need a real OS (syscall, dlopen, getenv) fails
 * cleanly instead of pretending.
 */

typedef unsigned long u64;
typedef unsigned int u32;
typedef unsigned char u8;
typedef long i64;

extern char __heap_start[];
extern long write(int fd, const void *buf, unsigned long n);
extern char __heap_end[];
void blood_trap_halt(void);

/* ---- free-list allocator ---- */

#define BLK_MAGIC 0xB100D05B10C4ULL
#define HDR_SIZE 64ULL

typedef struct Block {
    u64 size;              /* payload size */
    u64 magic;             /* BLK_MAGIC | used bit */
    struct Block *next;    /* free list, address-ordered */
    u64 pad[5];
} Block;

static Block *free_list;
static int heap_ready;

static u64 align_up(u64 v, u64 a) { return (v + a - 1) & ~(a - 1); }

static void heap_init(void) {
    u64 start = align_up((u64)__heap_start, 64);
    u64 end = (u64)__heap_end & ~63ULL;
    Block *b = (Block *)start;
    b->size = end - start - HDR_SIZE;
    b->magic = BLK_MAGIC;
    b->next = 0;
    free_list = b;
    heap_ready = 1;
}

static void *malloc_inner(u64 size) {
    if (!heap_ready) heap_init();
    if (size == 0) size = 16;
    size = align_up(size, 64);
    Block **pp = &free_list;
    while (*pp) {
        Block *b = *pp;
        if (b->size >= size) {
            if (b->size >= size + HDR_SIZE + 64) {
                Block *rest = (Block *)((char *)b + HDR_SIZE + size);
                rest->size = b->size - size - HDR_SIZE;
                rest->magic = BLK_MAGIC;
                rest->next = b->next;
                b->size = size;
                *pp = rest;
            } else {
                *pp = b->next;
            }
            b->magic = BLK_MAGIC | 1;
            b->next = 0;
            return (char *)b + HDR_SIZE;
        }
        pp = &b->next;
    }
    return 0;
}

static void free_inner(void *ptr) {
    if (!ptr) return;
    Block *b = (Block *)((char *)ptr - HDR_SIZE);
    if (((u64 *)ptr)[-2] == 0xB100D05A116EULL) {
        free_inner(((void **)ptr)[-1]);
        return;
    }
    if (b->magic != (BLK_MAGIC | 1)) return;
    b->magic = BLK_MAGIC;
    /* insert address-ordered, coalesce neighbours */
    Block **pp = &free_list;
    while (*pp && *pp < b) pp = &(*pp)->next;
    b->next = *pp;
    *pp = b;
    if (b->next && (char *)b + HDR_SIZE + b->size == (char *)b->next) {
        b->size += HDR_SIZE + b->next->size;
        b->next = b->next->next;
    }
    /* merge with previous if adjacent */
    Block *prev = 0;
    for (Block *c = free_list; c && c != b; c = c->next) prev = c;
    if (prev && (char *)prev + HDR_SIZE + prev->size == (char *)b) {
        prev->size += HDR_SIZE + b->size;
        prev->next = b->next;
    }
}

static volatile int alloc_lock;
static volatile u64 alloc_owner;
static volatile int alloc_depth;
static void alloc_acquire(void) {
    u64 id;
    __asm__ volatile("mov %%fs:0, %0" : "=r"(id));
    if (alloc_lock && alloc_owner == id) { alloc_depth++; return; }
    while (__sync_lock_test_and_set(&alloc_lock, 1)) {
        __asm__ volatile("pause");
    }
    alloc_owner = id;
    alloc_depth = 1;
}
static void alloc_release(void) {
    if (--alloc_depth == 0) {
        alloc_owner = 999;
        __sync_lock_release(&alloc_lock);
    }
}
void *malloc(u64 size) {
    alloc_acquire();
    void *p = malloc_inner(size);
    alloc_release();
    return p;
}
void free(void *ptr) {
    alloc_acquire();
    free_inner(ptr);
    alloc_release();
}
void *calloc(u64 n, u64 size) {
    u64 total = n * size;
    void *p = malloc(total);
    if (p) {
        u8 *c = p;
        for (u64 i = 0; i < total; i++) c[i] = 0;
    }
    return p;
}

void *realloc(void *ptr, u64 size) {
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return 0; }
    if (((u64 *)ptr)[-2] == 0xB100D05A116EULL) {
        void *np = malloc(size);
        if (!np) return 0;
        u8 *d = np; const u8 *s = ptr;
        for (u64 i = 0; i < size; i++) d[i] = s[i];
        free(ptr);
        return np;
    }
    Block *b = (Block *)((char *)ptr - HDR_SIZE);
    if (b->magic == (BLK_MAGIC | 1) && b->size >= size) return ptr;
    void *np = malloc(size);
    if (!np) return 0;
    u64 old = (b->magic == (BLK_MAGIC | 1)) ? b->size : size;
    u64 copy = old < size ? old : size;
    u8 *d = np; const u8 *s = ptr;
    for (u64 i = 0; i < copy; i++) d[i] = s[i];
    free(ptr);
    return np;
}

void *memalign(u64 align, u64 size) {
    if (align <= 16) return malloc(size);
    void *raw = malloc(size + align + 16);
    if (!raw) return 0;
    u64 aligned = align_up((u64)raw + 16, align);
    ((u64 *)aligned)[-2] = 0xB100D05A116EULL;
    ((void **)aligned)[-1] = raw;
    return (void *)aligned;
}
void *aligned_alloc(u64 align, u64 size) { return memalign(align, size); }
int posix_memalign(void **out, u64 align, u64 size) {
    void *p = memalign(align, size);
    if (!p) return 12;
    *out = p;
    return 0;
}

/* Heap stats for the shell `mem` command. */
u64 shim_heap_total(void) { return (u64)__heap_end - (u64)__heap_start; }
u64 shim_heap_free(void) {
    if (!heap_ready) heap_init();
    u64 total = 0;
    for (Block *b = free_list; b; b = b->next) total += b->size;
    return total;
}

/* ---- mmap family: anonymous memory is just heap memory ---- */

void *mmap(void *addr, u64 len, int prot, int flags, int fd, i64 off) {
    (void)addr; (void)prot; (void)flags; (void)fd; (void)off;
    void *p = memalign(4096, len);
    if (p) {
        u8 *c = p;
        for (u64 i = 0; i < len; i++) c[i] = 0;
    }
    return p ? p : (void *)-1;
}
int munmap(void *addr, u64 len) { (void)len; free(addr); return 0; }
int mprotect(void *addr, u64 len, int prot) { (void)addr; (void)len; (void)prot; return 0; }
int madvise(void *addr, u64 len, int advice) { (void)addr; (void)len; (void)advice; return 0; }

/* ---- hosted surface that must fail cleanly or no-op ---- */

static int errno_storage;
int *__errno_location(void) { return &errno_storage; }

long syscall(long n, ...) {
    if (n == 202) { /* futex: single-threaded, spurious wakeup is legal */
        __builtin_va_list ap;
        __builtin_va_start(ap, n);
        volatile unsigned *uaddr = __builtin_va_arg(ap, volatile unsigned *);
        int op = __builtin_va_arg(ap, int);
        unsigned val = __builtin_va_arg(ap, unsigned);
        __builtin_va_end(ap);
        if ((op & 0x7f) == 0 && uaddr && *uaddr != val) return -11; /* EAGAIN */
        return 0;
    }
    errno_storage = 38;
    return -1;
}
int getpid(void) { return 1; }
int sched_yield(void) { return 0; }
char *getenv(const char *name) { (void)name; return 0; }
static char *empty_env[] = {0};
char **environ = empty_env;
void *dlopen(const char *path, int flags) { (void)path; (void)flags; return 0; }
void *dlsym(void *handle, const char *name) { (void)handle; (void)name; return 0; }
int dlclose(void *handle) { (void)handle; return 0; }
char *dlerror(void) { return (char *)"no dynamic loader in BloodOS"; }

struct timespec { i64 tv_sec; i64 tv_nsec; };
extern volatile u64 shim_ticks;
int clock_gettime(int clk, struct timespec *ts) {
    (void)clk;
    if (ts) {
        ts->tv_sec = (i64)(shim_ticks / 100);
        ts->tv_nsec = (i64)(shim_ticks % 100) * 10000000;
    }
    return 0;
}
int nanosleep(const struct timespec *req, struct timespec *rem) {
    (void)req; (void)rem;
    return 0;
}

void abort(void) { blood_trap_halt(); }
void exit(int code) { (void)code; blood_trap_halt(); }
void _exit(int code) { (void)code; blood_trap_halt(); }
int __cxa_atexit(void (*fn)(void *), void *arg, void *dso) {
    (void)fn; (void)arg; (void)dso;
    return 0;
}
void *__dso_handle = 0;

/* pthread: kernel locks are no-ops; userland gets real clone+futex. */
#ifndef BLOOD_KERNEL
static long usys6(long n, long a1, long a2, long a3, long a4, long a5) {
    long ret;
    register long r10 __asm__("r10") = a4;
    register long r8 __asm__("r8") = a5;
    __asm__ volatile("int $0x80" : "=a"(ret)
        : "a"(n), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8)
        : "rcx", "r11", "memory");
    return ret;
}
__attribute__((naked)) static long uclone_thread(long flags, long stack,
        long ptid, long ctid, long tls) {
    __asm__ volatile(
        "mov %rcx, %r10\n"
        "mov 8(%rsp), %r8\n"
        "mov $56, %rax\n"
        "int $0x80\n"
        "test %rax, %rax\n"
        "jnz 1f\n"
        "pop %rbx\n"
        "pop %rax\n"
        "pop %rdi\n"
        "call *%rax\n"
        "mov %rax, 16(%rbx)\n"
        "mov $60, %rax\n"
        "xor %rdi, %rdi\n"
        "int $0x80\n"
        "1: ret\n");
}
struct uthread { void *fn; void *arg; void *result; int tid; };
extern char __tbss_start[] __attribute__((weak));
extern char __tbss_end[] __attribute__((weak));
extern void blood_thread_enter(void) __attribute__((weak));
static void *uthread_entry(void *p) {
    struct uthread *st = p;
    if (blood_thread_enter) blood_thread_enter();
    void *(*fn)(void *) = st->fn;
    return fn(st->arg);
}
int pthread_mutex_lock(void *m) {
    volatile int *lock = m;
    for (;;) {
        int expected = 0;
        if (__atomic_compare_exchange_n(lock, &expected, 1, 0,
                __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return 0;
        usys6(202, (long)lock, 0, 1, 0, 0);
    }
}
int pthread_mutex_unlock(void *m) {
    volatile int *lock = m;
    __atomic_store_n(lock, 0, __ATOMIC_RELEASE);
    usys6(202, (long)lock, 1, 1, 0, 0);
    return 0;
}
u64 pthread_self(void) { return (u64)usys6(186, 0, 0, 0, 0, 0); }
int pthread_create(void *t, void *a, void *fn, void *arg) {
    (void)a;
    long stack = usys6(9, 0, 131072, 3, 0, 0);
    if (stack < 0) return 11;
    struct uthread *st = (struct uthread *)(stack + 131072 - 64);
    st->fn = fn; st->arg = arg; st->result = 0; st->tid = 0;
    long *sp = (long *)(stack + 131072 - 8192);
    sp[0] = (long)st; sp[1] = (long)uthread_entry; sp[2] = (long)st;
    long tls = 0;
    long flags = 0x100 | 0x200 | 0x400 | 0x800 | 0x10000 | 0x40000
               | 0x100000 | 0x200000;
    if (__tbss_start && __tbss_end) {
        unsigned long tls_size = (unsigned long)(__tbss_end - __tbss_start);
        char *tls_block = (char *)(stack + 131072 - 4096);
        for (unsigned long i = 0; i < tls_size; i++) tls_block[i] = __tbss_start[i];
        tls = (long)(tls_block + tls_size);
        tls = (tls + 63) & ~63L;
        *(long *)tls = tls; /* TCB self-pointer */
        flags |= 0x80000; /* CLONE_SETTLS */
    }
    long pid = uclone_thread(flags, (long)sp, (long)&st->tid, (long)&st->tid, tls);
    if (pid < 0) return 11;
    *(u64 *)t = (u64)st;
    return 0;
}
int pthread_join(u64 t, void **ret) {
    struct uthread *st = (struct uthread *)t;
    while (st->tid != 0) usys6(202, (long)&st->tid, 0, st->tid, 0, 0);
    if (ret) *ret = st->result;
    return 0;
}
int pthread_detach(u64 t) { (void)t; return 0; }
#else
int pthread_mutex_lock(void *m) { (void)m; return 0; }
int pthread_mutex_unlock(void *m) { (void)m; return 0; }
u64 pthread_self(void) { return 1; }
int pthread_create(void *t, void *a, void *fn, void *arg) {
    (void)t; (void)a; (void)fn; (void)arg;
    return 11;
}
int pthread_join(u64 t, void **ret) { (void)t; (void)ret; return 3; }
int pthread_detach(u64 t) { (void)t; return 3; }
#endif
int pthread_mutex_init(void *m, void *a) { (void)m; (void)a; return 0; }
int pthread_mutex_destroy(void *m) { (void)m; return 0; }
int pthread_rwlock_rdlock(void *m) { (void)m; return 0; }
int pthread_rwlock_wrlock(void *m) { (void)m; return 0; }
int pthread_rwlock_unlock(void *m) { (void)m; return 0; }
int pthread_once(int *control, void (*init)(void)) {
    if (*control == 0) { init(); *control = 1; }
    return 0;
}
static void *tls_value;
int pthread_key_create(u32 *key, void (*dtor)(void *)) {
    (void)dtor;
    *key = 1;
    return 0;
}
void *pthread_getspecific(u32 key) { (void)key; return tls_value; }
int pthread_setspecific(u32 key, const void *value) {
    (void)key;
    tls_value = (void *)value;
    return 0;
}

/* ---- remaining libc surface referenced by std.rt ---- */

int getppid(void) { return 0; }
int getpagesize(void) { return 4096; }
u64 getauxval(u64 type) { return type == 6 ? 4096 : 0; } /* AT_PAGESZ */
int atexit(void (*fn)(void)) { (void)fn; return 0; }
int pthread_atfork(void (*a)(void), void (*b)(void), void (*c)(void)) {
    (void)a; (void)b; (void)c;
    return 0;
}
int open(const char *path, int flags, ...) {  (void)path; (void)flags; errno_storage = 2; return -1; }
int close(int fd) { (void)fd; return 0; }
long read(int fd, void *buf, u64 n) { (void)fd; (void)buf; (void)n; return 0; }
int fcntl(int fd, int cmd, ...) { (void)fd; (void)cmd; return -1; }
int fstat(int fd, void *st) {
    (void)fd;
    u8 *p = st;
    for (int i = 0; i < 144; i++) p[i] = 0;
    return -1;
}

/* Minimal snprintf/dprintf: %s %c %d %i %u %x %X with optional l/ll/z. */
typedef __builtin_va_list va_list;
#define va_start __builtin_va_start
#define va_arg __builtin_va_arg
#define va_end __builtin_va_end

static u64 fmt_u64(char *out, u64 v, unsigned base, int upper) {
    char tmp[24];
    u64 n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v) {
        u64 d = v % base;
        tmp[n++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
        v /= base;
    }
    for (u64 i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    return n;
}

static int vsnprintf_impl(char *buf, u64 cap, const char *fmt, va_list ap) {
    u64 pos = 0;
    for (const char *f = fmt; *f; f++) {
        if (*f != '%') {
            if (pos + 1 < cap) buf[pos] = *f;
            pos++;
            continue;
        }
        f++;
        if (*f == '%') {
            if (pos + 1 < cap) buf[pos] = '%';
            pos++;
            continue;
        }
        while (*f && ((*f >= '0' && *f <= '9') || *f == '-' || *f == '+' ||
                      *f == ' ' || *f == '#' || *f == '.'))
            f++;
        int lng = 0;
        while (*f == 'l' || *f == 'z' || *f == 'h') { lng = 1; f++; }
        char num[32];
        u64 nlen = 0;
        const char *str = 0;
        switch (*f) {
        case 's': str = va_arg(ap, const char *); if ((u64)str < 0x10000) str = "(null)"; break;
        case 'c': num[0] = (char)va_arg(ap, int); nlen = 1; break;
        case 'd': case 'i': {
            i64 v = lng ? va_arg(ap, i64) : va_arg(ap, int);
            if (v < 0) { num[nlen++] = '-'; v = -v; }
            nlen += fmt_u64(num + nlen, (u64)v, 10, 0);
            break;
        }
        case 'u': nlen = fmt_u64(num, lng ? va_arg(ap, u64) : va_arg(ap, unsigned), 10, 0); break;
        case 'x': nlen = fmt_u64(num, lng ? va_arg(ap, u64) : va_arg(ap, unsigned), 16, 0); break;
        case 'X': nlen = fmt_u64(num, lng ? va_arg(ap, u64) : va_arg(ap, unsigned), 16, 1); break;
        case 'p': {
            num[0] = '0'; num[1] = 'x';
            nlen = 2 + fmt_u64(num + 2, (u64)va_arg(ap, void *), 16, 0);
            break;
        }
        default: num[0] = *f; nlen = *f ? 1 : 0; break;
        }
        if (str) {
            while (*str) {
                if (pos + 1 < cap) buf[pos] = *str;
                pos++; str++;
            }
        } else {
            for (u64 i = 0; i < nlen; i++) {
                if (pos + 1 < cap) buf[pos] = num[i];
                pos++;
            }
        }
        if (!*f) break;
    }
    if (cap) buf[pos < cap ? pos : cap - 1] = 0;
    return (int)pos;
}

int snprintf(char *buf, u64 cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf_impl(buf, cap, fmt, ap);
    va_end(ap);
    return r;
}
int vsnprintf(char *buf, u64 cap, const char *fmt, va_list ap) {
    return vsnprintf_impl(buf, cap, fmt, ap);
}
extern long write(int fd, const void *buf, u64 n);
int dprintf(int fd, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf_impl(buf, sizeof buf, fmt, ap);
    va_end(ap);
    write(fd, buf, (u64)(r < 511 ? r : 511));
    return r;
}
int printf(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf_impl(buf, sizeof buf, fmt, ap);
    va_end(ap);
    write(1, buf, (u64)(r < 511 ? r : 511));
    return r;
}

int uname(void *buf) {
    char *p = buf;
    for (int i = 0; i < 390; i++) p[i] = 0;
    const char *sys = "BloodOS";
    const char *node = "bloodos";
    const char *rel = "0.1.0";
    const char *mach = "x86_64";
    for (int i = 0; sys[i]; i++) p[i] = sys[i];
    for (int i = 0; node[i]; i++) p[65 + i] = node[i];
    for (int i = 0; rel[i]; i++) p[130 + i] = rel[i];
    for (int i = 0; mach[i]; i++) p[260 + i] = mach[i];
    return 0;
}

/* ---- PoolTasks runtime surface (userland threads) ---- */
#ifndef BLOOD_KERNEL
long sysconf(int name) {
    if (name == 84) return 4; /* _SC_NPROCESSORS_ONLN */
    if (name == 30) return 4096; /* _SC_PAGESIZE */
    return -1;
}
int sched_getaffinity(int pid, unsigned long size, void *mask) {
    (void)pid;
    unsigned char *m = mask;
    for (unsigned long i = 0; i < size; i++) m[i] = 0;
    if (size > 0) m[0] = 0x0F; /* 4 CPUs */
    return 0;
}
int getrlimit(int resource, void *rlim) {
    (void)resource;
    unsigned long *r = rlim;
    r[0] = 1048576; r[1] = 1048576;
    return 0;
}
int eventfd(unsigned int initval, int flags) {
    (void)initval; (void)flags;
    return -1;
}
int epoll_ctl(int epfd, int op, int fd, void *event) {
    (void)epfd; (void)op; (void)fd; (void)event;
    return -1;
}
int pthread_getcpuclockid(u64 thread, int *clockid) {
    (void)thread;
    *clockid = 2; /* CLOCK_THREAD_CPUTIME_ID */
    return 0;
}
int pthread_attr_init(void *a) { (void)a; return 0; }
int pthread_attr_destroy(void *a) { (void)a; return 0; }
int pthread_attr_setstacksize(void *a, unsigned long s) { (void)a; (void)s; return 0; }
int pthread_attr_setguardsize(void *a, unsigned long s) { (void)a; (void)s; return 0; }
int bcmp(const void *a, const void *b, unsigned long n) {
    const unsigned char *x = a, *y = b;
    for (unsigned long i = 0; i < n; i++) if (x[i] != y[i]) return x[i] - y[i];
    return 0;
}
#endif
