#include "pthread.h"
static long syscall3(long n, long a, long b, long c) { return sys3_(n, a, b, c); }
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static void print_dec(long v) {
    char buf[24]; int i = 23; buf[i] = 0;
    if (v == 0) buf[--i] = '0';
    while (v > 0) { buf[--i] = '0' + v % 10; v /= 10; }
    print(buf + i);
}
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static long counter = 0;
static int ready = 0;
static void *worker(void *arg) {
    (void)arg;
    for (int i = 0; i < 10000; i++) {
        pthread_mutex_lock(&mutex);
        counter++;
        pthread_mutex_unlock(&mutex);
    }
    return (void *)42;
}
static void *waiter(void *arg) {
    (void)arg;
    pthread_mutex_lock(&mutex);
    while (!ready) pthread_cond_wait(&cond, &mutex);
    pthread_mutex_unlock(&mutex);
    print("threadtest cond waiter woke OK\n");
    return 0;
}
void start_main(long *sp);
__attribute__((naked)) void _start(void) { __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n"); }
void start_main(long *sp) {
    (void)sp;
    print("threadtest main pid="); print_dec(syscall3(39, 0, 0, 0));
    print(" tid="); print_dec((long)pthread_self()); print("\n");
    pthread_t th[4];
    for (int i = 0; i < 4; i++) pthread_create(&th[i], 0, worker, 0);
    for (int i = 0; i < 4; i++) {
        void *ret;
        pthread_join(th[i], &ret);
        print("threadtest joined ret="); print_dec((long)ret); print("\n");
    }
    print("threadtest counter="); print_dec(counter);
    print(counter == 40000 ? " OK\n" : " FAIL\n");
    pthread_t w;
    pthread_create(&w, 0, waiter, 0);
    syscall3(35, 50, 0, 0);
    pthread_mutex_lock(&mutex);
    ready = 1;
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mutex);
    pthread_join(w, 0);
    print("threadtest done\n");
    syscall3(60, counter == 40000 ? 0 : 1, 0, 0);
    for (;;) { }
}
