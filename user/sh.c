static long syscall3(long n, long a, long b, long c) {
    long ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return ret;
}
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) {
    unsigned long i = 0;
    while (a[i] && b[i] && a[i] == b[i]) i++;
    return a[i] == b[i];
}
static void print(const char *s) { syscall3(1, 1, (long)s, (long)slen(s)); }
static void printn(const char *s, long n) { syscall3(1, 1, (long)s, n); }

static char line[256];
static char *argvv[16];
static char pathbuf[128];

struct job { int id; long pid; int state; char cmd[64]; };
static struct job jobs[8];
static int next_job = 1;
static void print_dec(long v) {
    char buf[24]; int i = 23; buf[i] = 0;
    if (v == 0) buf[--i] = '0';
    while (v > 0) { buf[--i] = '0' + v % 10; v /= 10; }
    print(buf + i);
}
static int atoi_(const char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }
static struct job *find_job(int id) {
    for (int i = 0; i < 8; i++) if (jobs[i].id == id && jobs[i].pid > 0) return &jobs[i];
    return 0;
}
static struct job *add_job(long pid, const char *cmd, int state) {
    for (int i = 0; i < 8; i++) {
        if (jobs[i].pid == 0) {
            jobs[i].id = next_job++;
            jobs[i].pid = pid;
            jobs[i].state = state;
            int j = 0;
            while (cmd[j] && j < 63) { jobs[i].cmd[j] = cmd[j]; j++; }
            jobs[i].cmd[j] = 0;
            return &jobs[i];
        }
    }
    return 0;
}
/* poll jobs: update state, print done notifications */
static void reap_jobs(int notify) {
    for (int i = 0; i < 8; i++) {
        if (jobs[i].pid == 0) continue;
        long st;
        long r = syscall3(61, jobs[i].pid, (long)&st, 1 | 2);
        if (r == jobs[i].pid) {
            if ((st & 0xFF) == 0x7F) {
                jobs[i].state = 2; /* stopped */
            } else {
                if (notify) {
                    print("["); print_dec(jobs[i].id); print("] Done ");
                    print(jobs[i].cmd); print("\n");
                }
                jobs[i].pid = 0;
            }
        }
    }
}
static void wait_fg(long pid, const char *cmd) {
    syscall3(16, 0, 0x540F, pid); /* tcsetpgrp */
    long st;
    long r = syscall3(61, pid, (long)&st, 2); /* WUNTRACED */
    syscall3(16, 0, 0x540F, 0);
    if (r == pid && (st & 0xFF) == 0x7F) {
        struct job *j = add_job(pid, cmd, 2);
        print("\n["); print_dec(j ? j->id : 0); print("] Stopped ");
        print(cmd); print("\n");
    }
}

static int readline(void) {
    int n = 0;
    for (;;) {
        char ch;
        long r = syscall3(0, 0, (long)&ch, 1);
        if (r <= 0) continue;
        if (ch == '\n') { print("\n"); line[n] = 0; return n; }
        if (ch == 8) {
            if (n > 0) { n--; print("\b \b"); }
            continue;
        }
        if (n < 250) { line[n++] = ch; printn(&ch, 1); }
    }
}

static int split(char *s, char **out, int max) {
    int n = 0;
    while (*s && n < max) {
        while (*s == ' ') s++;
        if (!*s) break;
        out[n++] = s;
        while (*s && *s != ' ') s++;
        if (*s) *s++ = 0;
    }
    if (n < max) out[n] = 0;
    return n;
}

static long run_one(char **args, int argc, int in_fd, int out_fd, int close_fd) {
    if (argc == 0) return -1;
    long pid = syscall3(57, 0, 0, 0);
    if (pid == 0) {
        if (in_fd >= 0) { syscall3(33, in_fd, 0, 0); }
        if (out_fd >= 0) { syscall3(33, out_fd, 1, 0); }
        if (close_fd >= 0) syscall3(3, close_fd, 0, 0);
        if (in_fd > 2) syscall3(3, in_fd, 0, 0);
        if (out_fd > 2) syscall3(3, out_fd, 0, 0);
        char *envp[2] = {"PATH=/bin", 0};
        /* try as given, then bin/<cmd> */
        syscall3(59, (long)args[0], (long)args, (long)envp);
        int i = 0;
        const char *pre = "bin/";
        while (pre[i]) { pathbuf[i] = pre[i]; i++; }
        int j = 0;
        while (args[0][j] && i < 120) pathbuf[i++] = args[0][j++];
        pathbuf[i] = 0;
        syscall3(59, (long)pathbuf, (long)args, (long)envp);
        print("sh: command not found: ");
        print(args[0]);
        print("\n");
        syscall3(60, 127, 0, 0);
    }
    return pid;
}

void start_main(long *sp);
__attribute__((naked)) void _start(void) {
    __asm__ volatile("sub $8, %rsp\nmov %rsp, %rdi\nadd $8, %rdi\ncall start_main\n");
}
void start_main(long *sp) {
    (void)sp;
    print("BloodOS sh (userland) - help, exit\n");
    for (;;) {
        reap_jobs(1);
        char cwd[64];
        syscall3(79, (long)cwd, 64, 0);
        print("root@bloodos:");
        print(cwd[1] ? cwd : "~");
        print("# ");
        int n = readline();
        if (n == 0) continue;
        /* redirect > file and < file (single, at end) */
        char *redir_out = 0, *redir_in = 0;
        for (int i = 0; line[i]; i++) {
            if (line[i] == '>' && line[i+1] == ' ') {
                line[i] = 0; redir_out = line + i + 2;
            }
            if (line[i] == '<' && line[i+1] == ' ') {
                line[i] = 0; redir_in = line + i + 2;
            }
        }
        /* pipe split */
        char *left = line, *right = 0;
        for (int i = 0; line[i]; i++) {
            if (line[i] == '|' ) { line[i] = 0; right = line + i + 1; break; }
        }
        char *args1[16]; int argc1 = split(left, args1, 16);
        if (argc1 == 0) continue;
        if (!right && seq(args1[0], "exit")) break;
        if (!right && seq(args1[0], "cd")) {
            if (argc1 > 1 && syscall3(80, (long)args1[1], 0, 0) < 0)
                print("cd: no such directory\n");
            continue;
        }
        if (!right && seq(args1[0], "pwd")) {
            char cwd2[64]; syscall3(79, (long)cwd2, 64, 0);
            print(cwd2); print("\n"); continue;
        }
        if (!right && seq(args1[0], "jobs")) {
            reap_jobs(0);
            for (int i = 0; i < 8; i++) {
                if (jobs[i].pid == 0) continue;
                print("["); print_dec(jobs[i].id); print("] ");
                print(jobs[i].state == 2 ? "Stopped " : "Running ");
                print_dec(jobs[i].pid); print(" ");
                print(jobs[i].cmd); print("\n");
            }
            continue;
        }
        if (!right && (seq(args1[0], "fg") || seq(args1[0], "bg"))) {
            int id = argc1 > 1 ? atoi_(args1[1][0] == '%' ? args1[1] + 1 : args1[1]) : 0;
            struct job *j = 0;
            if (id) j = find_job(id);
            else for (int i = 7; i >= 0; i--) if (jobs[i].pid) { j = &jobs[i]; break; }
            if (!j) { print("sh: no such job\n"); continue; }
            long pid = j->pid;
            char cmd[64];
            for (int i = 0; i < 64; i++) cmd[i] = j->cmd[i];
            syscall3(62, pid, 18, 0); /* SIGCONT */
            if (seq(args1[0], "bg")) {
                j->state = 1;
                print("["); print_dec(j->id); print("] "); print(cmd); print(" &\n");
            } else {
                j->pid = 0;
                print(cmd); print("\n");
                wait_fg(pid, cmd);
            }
            continue;
        }
        if (!right && seq(args1[0], "kill")) {
            int sig = 15;
            int ai = 1;
            if (argc1 > 1 && args1[1][0] == '-') {
                const char *s = args1[1] + 1;
                if (seq(s, "STOP") || seq(s, "stop")) sig = 19;
                else if (seq(s, "CONT") || seq(s, "cont")) sig = 18;
                else if (seq(s, "KILL") || seq(s, "kill") || seq(s, "9")) sig = 9;
                else if (seq(s, "INT") || seq(s, "int")) sig = 2;
                else if (seq(s, "TERM") || seq(s, "term")) sig = 15;
                else sig = atoi_(s);
                ai = 2;
            }
            if (argc1 > ai) {
                const char *t = args1[ai];
                long pid;
                if (t[0] == '%') {
                    struct job *j = find_job(atoi_(t + 1));
                    pid = j ? j->pid : -1;
                } else pid = atoi_(t);
                if (pid > 0) syscall3(62, pid, sig, 0);
                else print("kill: no such job\n");
            }
            continue;
        }
        if (!right && seq(args1[0], "help")) {
            print("builtins: cd pwd exit help jobs fg bg kill\nprograms: ls cat echo sleep blood-hello init forktest pipetest sigtest httpd\npipe: ls bin | cat\nredirect: echo halo > out.txt ; cat < out.txt\nproc: cat /proc/cpuinfo  dev: ls /dev\njob: sleep 5 & ; jobs ; fg %1 ; Ctrl-Z stop, Ctrl-C kill fg\n");
            continue;
        }
        int in_fd = -1, out_fd = -1;
        if (redir_in) in_fd = (int)syscall3(2, (long)redir_in, 0, 0);
        if (redir_out) out_fd = (int)syscall3(2, (long)redir_out, 0x241, 0);
        if (right) {
            char *args2[16]; int argc2 = split(right, args2, 16);
            int fds[2];
            syscall3(22, (long)fds, 0, 0);
            run_one(args1, argc1, in_fd, fds[1], fds[0]);
            syscall3(3, fds[1], 0, 0);
            run_one(args2, argc2, fds[0], out_fd, fds[1]);
            syscall3(3, fds[0], 0, 0);
            long st; syscall3(61, -1, (long)&st, 0);
            syscall3(61, -1, (long)&st, 0);
        } else {
            int bg = 0;
            if (argc1 > 0 && seq(args1[argc1 - 1], "&")) {
                bg = 1;
                args1[--argc1] = 0;
            }
            char cmd[64];
            int ci = 0;
            for (int i = 0; args1[0][i] && ci < 63; i++) cmd[ci++] = args1[0][i];
            cmd[ci] = 0;
            long pid = run_one(args1, argc1, in_fd, out_fd, -1);
            if (bg) {
                struct job *j = add_job(pid, cmd, 1);
                print("["); print_dec(j ? j->id : 0); print("] ");
                print_dec(pid); print("\n");
            } else {
                wait_fg(pid, cmd);
            }
        }
        if (in_fd >= 0) syscall3(3, in_fd, 0, 0);
        if (out_fd >= 0) syscall3(3, out_fd, 0, 0);
    }
    syscall3(60, 0, 0, 0);
    for (;;) { }
}
