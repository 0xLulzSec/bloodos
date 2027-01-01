/* Minimal pthread for BloodOS: clone threads + futex mutex/cond. */
#ifndef BLOOD_PTHREAD_H
#define BLOOD_PTHREAD_H
static long sys6(long n, long a, long b, long c, long d, long e, long f) {
    long ret;
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    register long r9 __asm__("r9") = f;
    __asm__ volatile("int $0x80" : "=a"(ret)
        : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8), "r"(r9)
        : "rcx", "r11", "memory");
    return ret;
}
static long sys3_(long n, long a, long b, long c) { return sys6(n, a, b, c, 0, 0, 0); }

typedef unsigned long pthread_t;
typedef struct { volatile int lock; volatile int tid; } pthread_mutex_t;
typedef struct { volatile int seq; } pthread_cond_t;
#define PTHREAD_MUTEX_INITIALIZER {0, 0}
#define PTHREAD_COND_INITIALIZER {0}

struct thread_start { void *(*fn)(void *); void *arg; void *result; int tid; };
/* clone wrapper: child pops st/fn/arg from its stack, runs fn, exits */
__attribute__((naked)) static long clone_thread(long flags, long stack,
        long ptid, long ctid) {
    __asm__ volatile(
        "mov %rcx, %r10\n"      /* ctid -> r10 */
        "xor %r8, %r8\n"        /* tls = 0 */
        "xor %r9, %r9\n"
        "mov $56, %rax\n"
        "int $0x80\n"
        "test %rax, %rax\n"
        "jnz 1f\n"              /* parent: return pid */
        "pop %rbx\n"            /* st */
        "pop %rax\n"            /* fn */
        "pop %rdi\n"            /* arg */
        "call *%rax\n"
        "mov %rax, 16(%rbx)\n"  /* st->result */
        "mov $60, %rax\n"
        "xor %rdi, %rdi\n"
        "int $0x80\n"
        "1: ret\n");
}

static int futex_wait(volatile int *addr, int val) {
    return (int)sys3_(202, (long)addr, 0, val);
}
static int futex_wake(volatile int *addr, int n) {
    return (int)sys3_(202, (long)addr, 1, n);
}
static int pthread_mutex_lock(pthread_mutex_t *m) {
    for (;;) {
        int expected = 0;
        if (__atomic_compare_exchange_n(&m->lock, &expected, 1, 0,
                __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
            m->tid = (int)sys3_(186, 0, 0, 0);
            return 0;
        }
        futex_wait(&m->lock, 1);
    }
}
static int pthread_mutex_unlock(pthread_mutex_t *m) {
    m->tid = 0;
    __atomic_store_n(&m->lock, 0, __ATOMIC_RELEASE);
    futex_wake(&m->lock, 1);
    return 0;
}
static int pthread_mutex_init(pthread_mutex_t *m, void *a) {
    (void)a; m->lock = 0; m->tid = 0; return 0;
}
static int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) {
    int seq = c->seq;
    pthread_mutex_unlock(m);
    futex_wait(&c->seq, seq);
    pthread_mutex_lock(m);
    return 0;
}
static int pthread_cond_signal(pthread_cond_t *c) {
    __atomic_add_fetch(&c->seq, 1, __ATOMIC_RELEASE);
    futex_wake(&c->seq, 1);
    return 0;
}
static int pthread_cond_broadcast(pthread_cond_t *c) {
    __atomic_add_fetch(&c->seq, 1, __ATOMIC_RELEASE);
    futex_wake(&c->seq, 100);
    return 0;
}
static int pthread_cond_init(pthread_cond_t *c, void *a) {
    (void)a; c->seq = 0; return 0;
}
static pthread_t pthread_self(void) { return (pthread_t)sys3_(186, 0, 0, 0); }

static int pthread_create(pthread_t *t, void *attr, void *(*fn)(void *), void *arg) {
    (void)attr;
    long stack = sys3_(9, 0, 65536, 3); /* mmap RW */
    if (stack < 0) return 11;
    struct thread_start *st = (struct thread_start *)(stack + 65536 - 64);
    st->fn = fn; st->arg = arg; st->result = 0; st->tid = 0;
    long *sp = (long *)(stack + 65536 - 128);
    sp[0] = (long)st;
    sp[1] = (long)fn;
    sp[2] = (long)arg;
    long flags = 0x100 | 0x200 | 0x400 | 0x800 | 0x10000 | 0x40000
               | 0x100000 | 0x200000; /* VM FS FILES SIGHAND THREAD SYSVSEM PARENT_SETTID CHILD_CLEARTID */
    long pid = clone_thread(flags, (long)sp, (long)&st->tid, (long)&st->tid);
    if (pid < 0) return 11;
    *t = (pthread_t)st;
    return 0;
}
static int pthread_join(pthread_t t, void **ret) {
    struct thread_start *st = (struct thread_start *)t;
    while (st->tid != 0) futex_wait(&st->tid, st->tid);
    if (ret) *ret = st->result;
    return 0;
}
static int pthread_detach(pthread_t t) { (void)t; return 0; }
#endif
