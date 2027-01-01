/* Freestanding runtime shim for Blood-compiled kernel code.
 *
 * Blood 0.0.30 has no bare-metal target, so the kernel is built as a
 * linux-x64 staticlib and only the object defining blood_kernel_main is
 * linked. That object references a handful of runtime symbols; this file
 * provides freestanding versions of them:
 *
 *   __blood_export_jmp / __blood_rt_tls  TLS cells (defined in tls.S)
 *   __tls_get_addr                       returns our single static TLS block
 *   _setjmp                              trap recovery point (traps halt)
 *   __blood_export_enter/leave           export frame bookkeeping (no-op)
 *   __blood_trap_guard_reset             no-op
 *   __blood_trap_*                       generated in build/traps.S -> halt
 *
 * Plus the memcpy/memset family clang may emit, and a COM1 serial log so
 * headless QEMU runs can prove the kernel executed.
 */

typedef unsigned long u64;
typedef unsigned int u32;
typedef unsigned char u8;

extern char __blood_tls_base[];

void *__tls_get_addr(void *arg) {
    (void)arg;
    return __blood_tls_base;
}

/* Timer ticks (100 Hz), incremented by the IRQ0 handler in irq.S. */
volatile unsigned long shim_ticks;

/* __blood_export_enter/leave and __blood_trap_guard_reset come from the
 * real Blood runtime object pulled in by --gc-sections; it also defines
 * the TLS cells. Only the hosted bottom layer is shimmed here. */

/* ---- COM1 serial ---- */

static inline void outb(unsigned short port, u8 v) {
    __asm__ volatile("outb %0, %1" ::"a"(v), "Nd"(port));
}
static inline u8 inb(unsigned short port) {
    u8 v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static void serial_init(void) {
    outb(0x3F9, 0x00);
    outb(0x3FB, 0x80);
    outb(0x3F8, 0x01);
    outb(0x3F9, 0x00);
    outb(0x3FB, 0x03);
    outb(0x3FC, 0x03);
}

static void serial_putc(char c) {
    while ((inb(0x3FD) & 0x20) == 0) { }
    outb(0x3F8, (u8)c);
}

void shim_serial_putc(unsigned long c) { serial_init(); serial_putc((char)c); }
static void serial_puts(const char *s) {
    while (*s) serial_putc(*s++);
}

static void serial_puthex(u64 v) {
    const char *digits = "0123456789abcdef";
    serial_puts("0x");
    for (int i = 60; i >= 0; i -= 4) serial_putc(digits[(v >> i) & 0xF]);
}

void blood_trap_halt(void) {
    serial_init();
    serial_puts("\nBloodOS: BLOOD TRAP - kernel halted\n");
    for (;;) __asm__ volatile("cli; hlt");
}

extern void blood_thread_enter(void);
extern unsigned long blood_last_trap_code(void);
extern const char *blood_last_trap_msg(void);
void shim_thread_enter(void) { blood_thread_enter(); }

void shim_after_kernel(u64 magic) {
    serial_init();
    serial_puts("BloodOS: blood_kernel_main returned magic=");
    serial_puthex(magic);
    serial_puts(magic == 0x424C4F53ULL ? " OK\n" : " MISMATCH\n");
    if (magic != 0x424C4F53ULL) {
        serial_puts("BloodOS: trap code=");
        serial_puthex(blood_last_trap_code());
        serial_puts(" msg=");
        const char *m = blood_last_trap_msg();
        serial_puts(m ? m : "(null)");
        serial_puts("\n");
    }
}

/* ---- compiler runtime helpers ---- */

void *memcpy(void *dst, const void *src, u64 n) {
    u8 *d = dst; const u8 *s = src;
    for (u64 i = 0; i < n; i++) d[i] = s[i];
    return dst;
}
void *memmove(void *dst, const void *src, u64 n) {
    u8 *d = dst; const u8 *s = src;
    if (d < s) { for (u64 i = 0; i < n; i++) d[i] = s[i]; }
    else { for (u64 i = n; i > 0; i--) d[i - 1] = s[i - 1]; }
    return dst;
}
void *memset(void *dst, int c, u64 n) {
    u8 *d = dst;
    for (u64 i = 0; i < n; i++) d[i] = (u8)c;
    return dst;
}
int memcmp(const void *a, const void *b, u64 n) {
    const u8 *x = a, *y = b;
    for (u64 i = 0; i < n; i++) if (x[i] != y[i]) return x[i] - y[i];
    return 0;
}

/* libc string helpers the Blood runtime references */
unsigned long strlen(const char *s) {
    unsigned long n = 0;
    while (s[n]) n++;
    return n;
}
void *memchr(const void *s, int c, unsigned long n) {
    const unsigned char *p = s;
    for (unsigned long i = 0; i < n; i++)
        if (p[i] == (unsigned char)c) return (void *)(p + i);
    return 0;
}
int bcmp(const void *a, const void *b, unsigned long n) {
    return memcmp(a, b, n);
}

/* write(1|2) goes to COM1 so runtime diagnostics are visible headless. */
long write(int fd, const void *buf, unsigned long n) {
    if (fd != 1 && fd != 2) return -1;
    serial_init();
    const char *p = buf;
    for (unsigned long i = 0; i < n; i++) serial_putc(p[i]);
    return (long)n;
}

/* ---- interrupts: IDT + PIC remap + PIT 100 Hz + shared IRQ state ---- */

unsigned char shim_state[262144];
extern unsigned char wallpaper_raw[];
extern unsigned char icons_raw[];
unsigned long shim_state_ptr;
unsigned long shim_state_len;
unsigned long shim_vga_ptr;
unsigned long shim_vga_len;

unsigned long shim_inb(unsigned long port) { return inb((unsigned short)port); }
void shim_outb(unsigned long port, unsigned long val) {
    outb((unsigned short)port, (u8)val);
    /* io wait on port 0x80 for PIC programming */
    if (port == 0x20 || port == 0x21 || port == 0xA0 || port == 0xA1)
        outb(0x80, 0);
}
void shim_pause(void) { __asm__ volatile("pause"); }
void shim_cli(void) { __asm__ volatile("cli"); }
void shim_sti(void) { __asm__ volatile("sti"); }
unsigned long shim_inw(unsigned long port) {
    unsigned short v;
    __asm__ volatile("inw %1, %0" : "=a"(v) : "Nd"((unsigned short)port));
    return v;
}
void shim_outw(unsigned long port, unsigned long val) {
    __asm__ volatile("outw %0, %1" ::"a"((unsigned short)val), "Nd"((unsigned short)port));
}
unsigned long shim_inl(unsigned long port) {
    unsigned int v;
    __asm__ volatile("inl %1, %0" : "=a"(v) : "Nd"((unsigned short)port));
    return v;
}
void shim_outl(unsigned long port, unsigned long val) {
    __asm__ volatile("outl %0, %1" ::"a"((unsigned int)val), "Nd"((unsigned short)port));
}

/* Activate Blood-built page tables: NXE on, WP on, load CR3. */
unsigned long shim_paging_activate(unsigned long pml4) {
    unsigned long old;
    __asm__ volatile("mov %%cr3, %0" : "=r"(old));
    unsigned long efer;
    __asm__ volatile("rdmsr" : "=A"(efer) : "c"(0xC0000080u));
    efer |= 1UL << 11; /* NXE */
    __asm__ volatile("wrmsr" ::"A"(efer), "c"(0xC0000080u));
    unsigned long cr0;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 1UL << 16; /* WP */
    __asm__ volatile("mov %0, %%cr0" ::"r"(cr0));
    __asm__ volatile("mov %0, %%cr3" ::"r"(pml4) : "memory");
    return old;
}

struct idt_entry {
    unsigned short offset_lo;
    unsigned short selector;
    unsigned char ist;
    unsigned char type_attr;
    unsigned short offset_mid;
    unsigned int offset_hi;
    unsigned int zero;
} __attribute__((packed));

static struct idt_entry idt[256];
extern unsigned long irq_stub_table[];

void shim_scheduler_init(void);
void shim_gdt_init(void);
void shim_fs_capture(void);
void shim_irq_init(void) {
    shim_state_ptr = (unsigned long)shim_state;
    *(unsigned long *)(shim_state + 143000) = (unsigned long)wallpaper_raw;
    *(unsigned long *)(shim_state + 143008) = (unsigned long)icons_raw;
    shim_state_len = sizeof shim_state;
    shim_vga_ptr = 0xB8000;
    shim_vga_len = 4000;
    for (int i = 0; i < 48; i++) {
        unsigned long addr = irq_stub_table[i];
        idt[i].offset_lo = addr & 0xFFFF;
        idt[i].selector = 0x08;
        idt[i].ist = 0;
        idt[i].type_attr = 0x8E; /* present, ring 0, interrupt gate */
        idt[i].offset_mid = (addr >> 16) & 0xFFFF;
        idt[i].offset_hi = (addr >> 32) & 0xFFFFFFFF;
        idt[i].zero = 0;
    }
    struct {
        unsigned short limit;
        unsigned long base;
    } __attribute__((packed)) idtr = {sizeof idt - 1, (unsigned long)idt};
    __asm__ volatile("lidt %0" ::"m"(idtr));

    /* Remap PIC: IRQ0-7 -> 0x20-0x27, IRQ8-15 -> 0x28-0x2F */
    shim_outb(0x20, 0x11);
    shim_outb(0xA0, 0x11);
    shim_outb(0x21, 0x20);
    shim_outb(0xA1, 0x28);
    shim_outb(0x21, 0x04);
    shim_outb(0xA1, 0x02);
    shim_outb(0x21, 0x01);
    shim_outb(0xA1, 0x01);
    shim_outb(0x21, 0xFC); /* unmask IRQ0 (timer) + IRQ1 (keyboard) */
    shim_outb(0xA1, 0xFF);

    /* PIT channel 0 at 100 Hz */
    unsigned divisor = 1193182 / 100;
    shim_outb(0x43, 0x36);
    shim_outb(0x40, divisor & 0xFF);
    shim_outb(0x40, (divisor >> 8) & 0xFF);

    shim_fs_capture();
    shim_gdt_init();
    shim_scheduler_init();
    __asm__ volatile("sti");
}

/* ---- multiboot2 framebuffer (UEFI/GOP) ---- */

extern unsigned int multiboot_magic;
extern unsigned int multiboot_info;
static unsigned long fb_addr, fb_pitch, fb_width, fb_height, fb_bpp, fb_red_pos;
static unsigned char *acpi_rsdp;

static void parse_multiboot2(void) {
    if (multiboot_magic != 0x36d76289) return;
    unsigned char *info = (unsigned char *)(unsigned long)multiboot_info;
    unsigned total = *(unsigned *)info;
    unsigned off = 8;
    while (off + 8 <= total) {
        unsigned type = *(unsigned *)(info + off);
        unsigned size = *(unsigned *)(info + off + 4);
        if (type == 0) break;
        if ((type == 14 || type == 15) && size > 8) {
            acpi_rsdp = info + off + 8;
        }
        if (type == 8 && size >= 32) {
            unsigned long addr = *(unsigned long *)(info + off + 8);
            unsigned pitch = *(unsigned *)(info + off + 16);
            unsigned width = *(unsigned *)(info + off + 20);
            unsigned height = *(unsigned *)(info + off + 24);
            unsigned char bpp = info[off + 28];
            unsigned char fb_type = info[off + 29];
            if ((bpp == 32 || bpp == 24) && fb_type == 1 && addr < 0x100000000UL) {
                fb_addr = addr; fb_pitch = pitch;
                fb_width = width; fb_height = height; fb_bpp = bpp;
                fb_red_pos = size >= 38 ? info[off + 32] : 16;
            }
        }
        off += (size + 7) & ~7u;
    }
    if (fb_addr) {
        serial_init();
        serial_puts("BloodOS: framebuffer ");
        serial_puthex(fb_width);
        serial_puts("x");
        serial_puthex(fb_height);
        serial_puts(" pitch=");
        serial_puthex(fb_pitch);
        serial_puts(" addr=");
        serial_puthex(fb_addr);
        serial_puts("\n");
    }
}

/* Normalized memory map for the Blood frame allocator: {base,len,type} u64s */
static unsigned long mmap_entries[64 * 3];
static unsigned long mmap_count;

static void mmap_add(unsigned long base, unsigned long len, unsigned long type) {
    if (mmap_count >= 64 || len == 0) return;
    mmap_entries[mmap_count * 3] = base;
    mmap_entries[mmap_count * 3 + 1] = len;
    mmap_entries[mmap_count * 3 + 2] = type;
    mmap_count++;
}

static void parse_memory_map(void) {
    if (multiboot_magic == 0x36d76289) {
        unsigned char *info = (unsigned char *)(unsigned long)multiboot_info;
        unsigned total = *(unsigned *)info;
        unsigned off = 8;
        while (off + 8 <= total) {
            unsigned type = *(unsigned *)(info + off);
            unsigned size = *(unsigned *)(info + off + 4);
            if (type == 0) break;
            if (type == 6 && size >= 16) {
                unsigned entry_size = *(unsigned *)(info + off + 8);
                unsigned pos = off + 16;
                while (pos + 24 <= off + size && entry_size >= 24) {
                    unsigned long base = *(unsigned long *)(info + pos);
                    unsigned long len = *(unsigned long *)(info + pos + 8);
                    unsigned etype = *(unsigned *)(info + pos + 16);
                    mmap_add(base, len, etype);
                    pos += entry_size;
                }
            }
            off += (size + 7) & ~7u;
        }
    } else if (multiboot_magic == 0x2BADB002) {
        unsigned char *info = (unsigned char *)(unsigned long)multiboot_info;
        unsigned flags = *(unsigned *)info;
        if (flags & (1u << 6)) {
            unsigned mmap_len = *(unsigned *)(info + 44);
            unsigned mmap_addr = *(unsigned *)(info + 48);
            unsigned pos = 0;
            while (pos + 24 <= mmap_len) {
                unsigned char *e = (unsigned char *)(unsigned long)(mmap_addr + pos);
                unsigned entry_size = *(unsigned *)e;
                unsigned long base = *(unsigned long *)(e + 4);
                unsigned long len = *(unsigned long *)(e + 12);
                unsigned etype = *(unsigned *)(e + 20);
                mmap_add(base, len, etype);
                pos += entry_size + 4;
            }
        }
    }
    serial_init();
    serial_puts("BloodOS: memory map entries=");
    serial_puthex(mmap_count);
    serial_puts("\n");
}

extern char __kernel_end[], __text_start[], __text_end[], __rodata_end[];
static unsigned char virtio_dma[65536] __attribute__((aligned(4096)));
static unsigned char net_dma[131072] __attribute__((aligned(4096)));
static unsigned char usb_dma[65536] __attribute__((aligned(4096)));
extern char stack_bottom[], stack_top[];

static void state_put(unsigned long off, unsigned long v) {
    *(unsigned long *)(shim_state + off) = v;
}

extern unsigned long blood_kernel_main(unsigned char *vga, unsigned long vga_len,
    unsigned char *fb, unsigned long fb_len,
    unsigned long pitch, unsigned long width, unsigned long height,
    unsigned long bpp, unsigned long red_pos,
    unsigned char *state, unsigned long state_len,
    unsigned char *mmap, unsigned long mmap_len);
unsigned long shim_kernel_main(void) {
    parse_multiboot2();
    parse_memory_map();
    state_put(544, (unsigned long)__kernel_end);
    state_put(552, (unsigned long)__text_start);
    state_put(560, (unsigned long)__text_end);
    state_put(568, (unsigned long)__rodata_end);
    state_put(576, (unsigned long)stack_bottom);
    state_put(584, (unsigned long)stack_top);
    state_put(592, fb_addr);
    state_put(600, fb_pitch * fb_height);
    state_put(640, (unsigned long)virtio_dma);
    state_put(648, sizeof virtio_dma);
    state_put(712, (unsigned long)net_dma);
    state_put(6408, (unsigned long)usb_dma);
    return blood_kernel_main((unsigned char *)0xB8000, 4000,
        (unsigned char *)fb_addr, fb_pitch * fb_height,
        fb_pitch, fb_width, fb_height, fb_bpp, fb_red_pos,
        shim_state, sizeof shim_state,
        (unsigned char *)mmap_entries, mmap_count * 24);
}

extern void blood_shell(unsigned char *vga, unsigned long vga_len,
                        unsigned char *state, unsigned long state_len,
                        unsigned char *fb, unsigned long fb_len,
                        unsigned long pitch, unsigned long width,
                        unsigned long height, unsigned long bpp, unsigned long red_pos);
void shim_shell(void) {
    blood_shell((unsigned char *)0xB8000, 4000, shim_state, sizeof shim_state,
                (unsigned char *)fb_addr, fb_pitch * fb_height,
                fb_pitch, fb_width, fb_height, fb_bpp, fb_red_pos);
}

/* ---- scheduler mechanics: task stacks, spawn, sleep, yield ---- */

static unsigned char task_stacks[8][65536] __attribute__((aligned(16)));
extern void task_trampoline(void);
extern void irq_stub_129(void);

static unsigned long *task_entry(unsigned long slot) {
    return (unsigned long *)(shim_state + 1024 + slot * 128);
}

void shim_scheduler_init(void) {
    unsigned long *t0 = task_entry(0);
    t0[0] = 3; /* running: shell/main */
    t0[3] = 0; /* id */
    *(unsigned long *)(shim_state + 768) = 0; /* current */
    *(unsigned long *)(shim_state + 776) = 1; /* count */
    /* IDT yield gate 0x81 */
    unsigned long addr = (unsigned long)irq_stub_129;
    idt[129].offset_lo = addr & 0xFFFF;
    idt[129].selector = 0x08;
    idt[129].ist = 0;
    idt[129].type_attr = 0x8E;
    idt[129].offset_mid = (addr >> 16) & 0xFFFF;
    idt[129].offset_hi = (addr >> 32) & 0xFFFFFFFF;
    idt[129].zero = 0;
    extern void irq_stub_128(void);
    addr = (unsigned long)irq_stub_128;
    idt[128].offset_lo = addr & 0xFFFF;
    idt[128].selector = 0x08;
    idt[128].ist = 0;
    idt[128].type_attr = 0xEE; /* present, ring 3 callable, interrupt gate */
    idt[128].offset_mid = (addr >> 16) & 0xFFFF;
    idt[128].offset_hi = (addr >> 32) & 0xFFFFFFFF;
    idt[128].zero = 0;
}

unsigned long shim_spawn_task(unsigned long id) {
    for (unsigned long slot = 1; slot < 8; slot++) {
        unsigned long *t = task_entry(slot);
        if (t[0] != 0) continue;
        unsigned long top = (unsigned long)(task_stacks[slot] + sizeof task_stacks[slot]);
        top &= ~15UL;
        unsigned long *frame = (unsigned long *)(top - 176);
        for (int i = 0; i < 22; i++) frame[i] = 0;
        frame[9] = id;                          /* rdi */
        frame[15] = 129;                        /* vector */
        frame[17] = (unsigned long)task_trampoline; /* rip */
        frame[18] = 0x08;                       /* cs */
        frame[19] = 0x202;                      /* rflags IF */
        frame[20] = top - 8;                    /* rsp */
        frame[21] = 0x10;                       /* ss */
        t[1] = (unsigned long)frame;            /* saved rsp */
        t[2] = 0;                               /* wake */
        t[3] = id;
        t[4] = 0;                               /* counter */
        t[5] = top;
        t[0] = 1;                               /* runnable */
        *(unsigned long *)(shim_state + 776) += 1;
        return slot;
    }
    return 0;
}

void shim_task_yield(void) { __asm__ volatile("int $0x81"); }

void shim_task_sleep(unsigned long ticks) {
    unsigned long current = *(unsigned long *)(shim_state + 768);
    unsigned long *t = task_entry(current);
    t[2] = *(unsigned long *)shim_state + ticks;
    t[0] = 2; /* sleeping; timer handler wakes */
    shim_task_yield();
}

/* ---- GDT with user segments + TSS, ring-3 task spawn ---- */

static unsigned long gdt[7];
static unsigned char tss[104] __attribute__((aligned(16)));
extern char stack_top[];

void shim_gdt_init(void) {
    gdt[0] = 0;
    gdt[1] = 0x00AF9A000000FFFFUL; /* kernel code 0x08 */
    gdt[2] = 0x00CF92000000FFFFUL; /* kernel data 0x10 */
    gdt[3] = 0x00CFF2000000FFFFUL; /* user data   0x1B */
    gdt[4] = 0x00AFFA000000FFFFUL; /* user code   0x23 */
    unsigned long base = (unsigned long)tss;
    unsigned long limit = sizeof tss - 1;
    gdt[5] = (limit & 0xFFFF) | ((base & 0xFFFFFF) << 16) |
             (0x89UL << 40) | (((limit >> 16) & 0xF) << 48) |
             (((base >> 24) & 0xFF) << 56);
    gdt[6] = base >> 32;
    *(unsigned long *)(tss + 4) = (unsigned long)stack_top; /* rsp0 */
    struct {
        unsigned short limit;
        unsigned long base;
    } __attribute__((packed)) gdtr = {sizeof gdt - 1, (unsigned long)gdt};
    __asm__ volatile(
        "lgdt %0\n"
        "mov $0x10, %%ax\n"
        "mov %%ax, %%ds\n"
        "mov %%ax, %%es\n"
        "mov %%ax, %%ss\n"
        "pushq $0x08\n"
        "lea 1f(%%rip), %%rax\n"
        "pushq %%rax\n"
        ".byte 0x48, 0xCB\n" /* retfq */
        "1:\n"
        "mov $0x28, %%ax\n"
        "ltr %%ax\n"
        ::"m"(gdtr)
        : "rax", "memory");
}

extern unsigned char ap_tss[4][104];
void shim_set_kernel_stack(unsigned long slot) {
    unsigned long top = slot == 0
        ? (unsigned long)stack_top
        : (unsigned long)(task_stacks[slot] + sizeof task_stacks[slot]);
    unsigned int id = (*(volatile unsigned int *)0xFEE00020UL) >> 24;
    if (id > 0 && id < 4) {
        *(unsigned long *)(ap_tss[id] + 4) = top;
    } else {
        *(unsigned long *)(tss + 4) = top;
    }
}

unsigned long shim_spawn_user(unsigned long entry, unsigned long user_stack,
                              unsigned long id, unsigned long cr3,
                              unsigned long parent_pid) {
    for (unsigned long slot = 1; slot < 8; slot++) {
        unsigned long *t = task_entry(slot);
        if (t[0] != 0) continue;
        unsigned long top = (unsigned long)(task_stacks[slot] + sizeof task_stacks[slot]);
        top &= ~15UL;
        unsigned long *frame = (unsigned long *)(top - 176);
        for (int i = 0; i < 22; i++) frame[i] = 0;
        frame[15] = 129;
        frame[17] = entry;      /* rip */
        frame[18] = 0x23;       /* user cs */
        frame[19] = 0x202;      /* rflags IF */
        frame[20] = user_stack; /* user rsp */
        frame[21] = 0x1B;       /* user ss */
        t[1] = (unsigned long)frame;
        t[2] = 0;
        t[3] = id;
        t[4] = 0;
        t[5] = top;
        t[6] = 1;               /* kind: user */
        t[8] = cr3;
        t[9] = parent_pid;
        t[10] = 0; t[11] = 0; t[12] = 0; t[13] = 0; t[14] = 0; t[15] = 0;
        *(unsigned long *)(shim_state + 102528 + slot * 8) =
            *(unsigned long *)(shim_state + 102696); /* next affinity */
        *(unsigned long *)(shim_state + 102696) = 0;
        *(unsigned long *)(shim_state + 102824 + slot * 8) = 0; /* tgid */
        *(unsigned long *)(shim_state + 102888 + slot * 8) = 0; /* clear_tid */
        *(unsigned long *)(shim_state + 102952 + slot * 8) = 0; /* futex addr */
        *(unsigned long *)(shim_state + 102760 + slot * 8) = 0; /* sleep deadline */
        t[0] = 1;               /* runnable */
        *(unsigned long *)(shim_state + 776) += 1;
        return slot;
    }
    return 0;
}

unsigned long shim_redirect_putc(unsigned long c) {
    if (*(unsigned long *)(shim_state + 6200)) {
        unsigned long len = *(unsigned long *)(shim_state + 6208);
        if (len < 4096) {
            shim_state[40960 + len] = (unsigned char)c;
            *(unsigned long *)(shim_state + 6208) = len + 1;
        }
        return 1;
    }
    return 0;
}

void shim_fs_capture(void);
void shim_set_fs_base(unsigned long base) {
    if (base == 0) {
        extern unsigned long kernel_fs_base_for_set(void);
        base = kernel_fs_base_for_set();
        if (base == 0) return;
    }
    unsigned int lo = (unsigned int)base;
    unsigned int hi = (unsigned int)(base >> 32);
    __asm__ volatile("wrmsr" ::"c"(0xC0000100), "a"(lo), "d"(hi));
}

static unsigned long kernel_fs_base;
static unsigned char ap_tls[4][8192] __attribute__((aligned(64)));
static unsigned long ap_fs_base[4];
extern char __tbss_start[], __tbss_end[];
static unsigned long kernel_fs_for_cpu(unsigned int id) {
    if (id == 0) return kernel_fs_base;
    if (!ap_fs_base[id]) {
        unsigned long size = __tbss_end - __tbss_start;
        unsigned char *dst = ap_tls[id] + 8192 - ((size + 63) & ~63UL);
        for (unsigned long i = 0; i < size; i++) dst[i] = __tbss_start[i];
        ap_fs_base[id] = (unsigned long)(ap_tls[id] + 8192);
        *(unsigned long *)ap_fs_base[id] = ap_fs_base[id];
    }
    return ap_fs_base[id];
}
static unsigned long saved_fs_base[4];
static volatile int kernel_lock;
static unsigned int cpu_id_raw(void) {
    /* LAPIC ID register; BSP before LAPIC enable reads 0 in QEMU. */
    return (*(volatile unsigned int *)0xFEE00020UL) >> 24;
}
unsigned long shim_cpu_id(void) { return cpu_id_raw() % 4; }
unsigned long shim_current_slot(void) {
    unsigned int id = cpu_id_raw() % 4;
    if (id == 0) return *(unsigned long *)(shim_state + 768);
    return *(unsigned long *)(shim_state + 102592 + id * 8);
}
void shim_lapic_eoi(void) {
    *(volatile unsigned int *)0xFEE000B0UL = 0;
}
static unsigned long rdmsr_fs(void) {
    unsigned int lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(0xC0000100));
    return ((unsigned long)hi << 32) | lo;
}
void shim_fs_capture(void) { kernel_fs_base = rdmsr_fs(); }
void shim_fs_enter(void) {
    while (__sync_lock_test_and_set(&kernel_lock, 1)) {
        __asm__ volatile("pause");
    }
    unsigned int id = cpu_id_raw() % 4;
    saved_fs_base[id] = rdmsr_fs();
    unsigned long kfs = kernel_fs_for_cpu(id);
    if (kfs) shim_set_fs_base(kfs);
}
void shim_fs_exit(void) {
    unsigned int id = cpu_id_raw() % 4;
    unsigned long current = shim_current_slot();
    unsigned long want = 0;
    if (current < 8) {
        unsigned long *task = (unsigned long *)(shim_state + 1024 + current * 128);
        want = task[15]; /* fs_base at +120 */
    }
    shim_set_fs_base(want ? want : (kernel_fs_for_cpu(id) ? kernel_fs_for_cpu(id) : saved_fs_base[id]));
    __sync_lock_release(&kernel_lock);
}

unsigned long kernel_fs_base_for_set(void) { return kernel_fs_base; }

/* ---- SMP: ACPI MADT, LAPIC, AP startup via INIT-SIPI ---- */
extern unsigned char ap_trampoline_start[], ap_trampoline_end[];
static unsigned char ap_stacks[8][16384] __attribute__((aligned(16)));
static volatile unsigned long *lapic = (volatile unsigned long *)0xFEE00000UL;
static unsigned int lapic_read(unsigned int off) {
    return *(volatile unsigned int *)((unsigned char *)lapic + off);
}
static void lapic_write(unsigned int off, unsigned int val) {
    *(volatile unsigned int *)((unsigned char *)lapic + off) = val;
}
static void lapic_icr(unsigned int dest, unsigned int cmd) {
    while (lapic_read(0x300) & (1u << 12)) { }
    lapic_write(0x310, dest << 24);
    lapic_write(0x300, cmd);
    while (lapic_read(0x300) & (1u << 12)) { }
}
static void delay_ticks(unsigned long n) {
    unsigned long start = *(unsigned long *)(shim_state + 0);
    while (*(unsigned long *)(shim_state + 0) - start < n) {
        __asm__ volatile("pause");
    }
}
/* Per-CPU workqueue: jobs at shim_state+82560, 64 x 40B:
 * +0 state (0 empty,1 queued,2 running,3 done), +8 type, +16 arg,
 * +24 result, +32 cpu. APs claim queued jobs (per-CPU scheduler). */
static unsigned long work_compute(unsigned long type, unsigned long arg) {
    if (type == 1) {                     /* sum 1..arg */
        unsigned long sum = 0;
        for (unsigned long i = 1; i <= arg; i++) sum += i;
        return sum;
    }
    if (type == 2) {                     /* fib(arg) iterative */
        unsigned long a = 0, b = 1;
        for (unsigned long i = 0; i < arg; i++) {
            unsigned long t = a + b; a = b; b = t;
        }
        return a;
    }
    /* prime count <= arg */
    unsigned long count = 0;
    for (unsigned long n = 2; n <= arg; n++) {
        int prime = 1;
        for (unsigned long d = 2; d * d <= n; d++) {
            if (n % d == 0) { prime = 0; break; }
        }
        count += prime;
    }
    return count;
}
unsigned long shim_work_submit(unsigned long type, unsigned long arg) {
    for (int i = 0; i < 64; i++) {
        unsigned long *job = (unsigned long *)(shim_state + 82560 + i * 40);
        unsigned long expected = 0;
        if (__sync_bool_compare_and_swap(&job[0], expected, 2)) {
            job[1] = type; job[2] = arg; job[3] = 0; job[4] = 999;
            __sync_synchronize();
            job[0] = 1;
            return (unsigned long)i;
        }
    }
    return 999;
}
unsigned long shim_work_clear(void) {
    for (int i = 0; i < 64; i++) {
        unsigned long *job = (unsigned long *)(shim_state + 82560 + i * 40);
        if (job[0] == 3) job[0] = 0;
    }
    return 0;
}
unsigned long shim_work_done(unsigned long id) {
    if (id >= 64) return 1;
    return *(unsigned long *)(shim_state + 82560 + id * 40) == 3;
}
unsigned long shim_work_result(unsigned long id) {
    if (id >= 64) return 0;
    return *(unsigned long *)(shim_state + 82560 + id * 40 + 24);
}
unsigned long shim_work_cpu(unsigned long id) {
    if (id >= 64) return 999;
    return *(unsigned long *)(shim_state + 82560 + id * 40 + 32);
}
unsigned long shim_lapic_timer_tick(void) {
    unsigned int id = lapic_read(0x20) >> 24;
    unsigned long *ticks = (unsigned long *)(shim_state + 6348 + (id % 4) * 8);
    __sync_fetch_and_add(ticks, 1);
    lapic_write(0xB0, 0);
    return *(unsigned long *)(shim_state + 102592 + (id % 4) * 8);
}
unsigned char ap_tss[4][104] __attribute__((aligned(16)));
static unsigned long ap_gdt[4][7];
static unsigned long ap_idle_frames[4][22] __attribute__((aligned(16)));
extern void ap_dispatch(unsigned long frame_rsp);
static void ap_idle_entry(void);
static void ap_setup_gdt(unsigned int id) {
    unsigned long *g = ap_gdt[id];
    g[0] = 0;
    g[1] = 0x00AF9A000000FFFFUL;
    g[2] = 0x00CF92000000FFFFUL;
    g[3] = 0x00CFF2000000FFFFUL;
    g[4] = 0x00AFFA000000FFFFUL;
    unsigned long base = (unsigned long)ap_tss[id];
    unsigned long limit = sizeof ap_tss[id] - 1;
    g[5] = (limit & 0xFFFF) | ((base & 0xFFFFFF) << 16) |
           (0x89UL << 40) | (((limit >> 16) & 0xF) << 48) |
           (((base >> 24) & 0xFF) << 56);
    g[6] = base >> 32;
    *(unsigned long *)(ap_tss[id] + 4) =
        (unsigned long)(ap_stacks[id + 4] + sizeof ap_stacks[id + 4]);
    struct {
        unsigned short limit;
        unsigned long base;
    } __attribute__((packed)) gdtr = {sizeof ap_gdt[id] - 1, (unsigned long)g};
    __asm__ volatile(
        "lgdt %0\n"
        "mov $0x10, %%ax\n"
        "mov %%ax, %%ds\n"
        "mov %%ax, %%es\n"
        "mov %%ax, %%ss\n"
        "pushq $0x08\n"
        "lea 1f(%%rip), %%rax\n"
        "pushq %%rax\n"
        ".byte 0x48, 0xCB\n"
        "1:\n"
        "mov $0x28, %%ax\n"
        "ltr %%ax\n"
        ::"m"(gdtr)
        : "rax", "memory");
}
static void ap_idle_entry(void) {
    unsigned int id = lapic_read(0x20) >> 24;
    unsigned long *counter = (unsigned long *)(shim_state + 6308 + (id % 4) * 8);
    __asm__ volatile("sti");
    for (;;) {
        __sync_fetch_and_add(counter, 1);
        int did_work = 0;
        for (int i = 0; i < 64; i++) {
            unsigned long *job = (unsigned long *)(shim_state + 82560 + i * 40);
            if (__sync_bool_compare_and_swap(&job[0], 1, 2)) {
                job[4] = id;
                job[3] = work_compute(job[1], job[2]);
                __sync_synchronize();
                job[0] = 3;
                did_work = 1;
            }
        }
        /* Claim a runnable user task with affinity for this AP. */
        for (int slot = 1; slot < 8; slot++) {
            unsigned long *t = (unsigned long *)(shim_state + 1024 + slot * 128);
            unsigned long affinity =
                *(unsigned long *)(shim_state + 102528 + slot * 8);
            if (affinity != id) continue;
            if (__sync_bool_compare_and_swap(&t[0], 1, 3)) {
                *(unsigned long *)(shim_state + 102592 + id * 8) = slot;
                shim_set_kernel_stack(slot);
                if (t[8]) {
                    __asm__ volatile("mov %0, %%cr3" ::"r"(t[8]) : "memory");
                }
                shim_set_fs_base(t[15] ? t[15] : kernel_fs_for_cpu(id));
                ap_dispatch(t[1]);
            }
        }
        if (!did_work) __asm__ volatile("hlt");
    }
}
void ap_main(void) {
    /* Enable LAPIC, LAPIC timer, per-CPU GDT/TSS, scheduler idle loop. */
    lapic_write(0xF0, lapic_read(0xF0) | 0x1FF);
    lapic_write(0x350, 0x10000);              /* AP: mask LINT0 (PIC is BSP) */
    lapic_write(0x360, 0x10000);
    unsigned int id = lapic_read(0x20) >> 24;
    ap_setup_gdt(id % 4);
    /* Fabricate idle frame for blood_schedule AP branch. */
    unsigned long top = (unsigned long)(ap_stacks[(id % 4) + 4] + sizeof ap_stacks[(id % 4) + 4]);
    top &= ~15UL;
    unsigned long *frame = ap_idle_frames[id % 4];
    for (int i = 0; i < 22; i++) frame[i] = 0;
    frame[15] = 129;
    frame[17] = (unsigned long)ap_idle_entry;
    frame[18] = 0x08;
    frame[19] = 0x202;
    frame[20] = top - 8;
    frame[21] = 0x10;
    *(unsigned long *)(shim_state + 102624 + (id % 4) * 8) = (unsigned long)frame;
    *(unsigned long *)(shim_state + 102592 + (id % 4) * 8) = 999;
    lapic_write(0x3E0, 0x3);                  /* timer divide by 16 */
    lapic_write(0x320, 0x200F1);              /* periodic, vector 0xF1 */
    lapic_write(0x380, 100000);               /* initial count */
    unsigned long *online = (unsigned long *)(shim_state + 6300);
    __sync_fetch_and_add(online, 1);
    shim_serial_putc('A'); shim_serial_putc('P');
    shim_serial_putc('0' + (id % 10)); shim_serial_putc('\n');
    ap_idle_entry();
}
void shim_ipi_handler(void) {
    unsigned long *ipi = (unsigned long *)(shim_state + 6340);
    __sync_fetch_and_add(ipi, 1);
    lapic_write(0xB0, 0);
}
extern unsigned long irq_stub_table[];
static int mem_eq(const unsigned char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) if (a[i] != (unsigned char)b[i]) return 0;
    return 1;
}
unsigned long shim_smp_init(void) {
    if (*(unsigned long *)(shim_state + 6300) > 0) {
        return *(unsigned long *)(shim_state + 6300);
    }
    /* Find RSDP in BIOS area. */
    unsigned char *rsdp = acpi_rsdp;
    if (!rsdp || !mem_eq(rsdp, "RSD PTR ", 8)) {
        rsdp = 0;
        for (unsigned long addr = 0xE0000; addr < 0x100000; addr += 16) {
            if (mem_eq((unsigned char *)addr, "RSD PTR ", 8)) { rsdp = (unsigned char *)addr; break; }
        }
    }
    if (!rsdp) {
        *(unsigned long *)(shim_state + 6300) = 1;
        return 1;
    }
    unsigned char *madt = 0;
    unsigned long xsdt_addr = rsdp[15] >= 2 ? *(unsigned long *)(rsdp + 24) : 0;
    if (xsdt_addr) {
        unsigned char *xsdt = (unsigned char *)xsdt_addr;
        unsigned int xsdt_len = *(unsigned int *)(xsdt + 4);
        for (unsigned int off = 36; off + 8 <= xsdt_len; off += 8) {
            unsigned char *tbl = (unsigned char *)*(unsigned long *)(xsdt + off);
            if (mem_eq(tbl, "APIC", 4)) { madt = tbl; break; }
        }
    }
    if (!madt) {
        unsigned int rsdt_addr = *(unsigned int *)(rsdp + 16);
        unsigned char *rsdt = (unsigned char *)(unsigned long)rsdt_addr;
        unsigned int rsdt_len = *(unsigned int *)(rsdt + 4);
        for (unsigned int off = 36; off + 4 <= rsdt_len; off += 4) {
            unsigned char *tbl = (unsigned char *)(unsigned long)*(unsigned int *)(rsdt + off);
            if (mem_eq(tbl, "APIC", 4)) { madt = tbl; break; }
        }
    }
    if (!madt) {
        *(unsigned long *)(shim_state + 6300) = 1;
        return 1;
    }
    unsigned int madt_len = *(unsigned int *)(madt + 4);
    unsigned int ids[8]; int nids = 0;
    for (unsigned int off = 44; off + 2 <= madt_len;) {
        unsigned char type = madt[off];
        unsigned char len = madt[off + 1];
        if (len < 2) break;
        if (type == 0 && len >= 8 && (madt[off + 4] & 1) && nids < 8) {
            ids[nids++] = madt[off + 3];
        }
        if (type == 2 && len >= 10 && madt[off + 2] == 0) {
            /* Interrupt source override: ISA IRQ -> GSI */
            unsigned int src = madt[off + 3];
            unsigned int gsi = *(unsigned int *)(madt + off + 4);
            if (src < 2) {
                *(unsigned long *)(shim_state + 102680 + src * 8) = gsi + 1;
            }
        }
        if (type == 1 && len >= 12) {
            *(unsigned long *)(shim_state + 102656) =
                *(unsigned int *)(madt + off + 4);
            *(unsigned long *)(shim_state + 102664) =
                *(unsigned int *)(madt + off + 8);
        }
        off += len;
    }
    if (nids <= 1) {
        *(unsigned long *)(shim_state + 6300) = 1;
        return 1;
    }
    /* Enable BSP LAPIC + IPI IDT entry 0xF0 (stub index 48). */
    lapic_write(0xF0, lapic_read(0xF0) | 0x1FF);
    lapic_write(0x350, 0x700);
    lapic_write(0x360, 0x400);
    unsigned int bsp_id = lapic_read(0x20) >> 24;
    unsigned long addr = irq_stub_table[48];
    idt[0xF0].offset_lo = addr & 0xFFFF;
    idt[0xF0].selector = 0x08;
    idt[0xF0].ist = 0;
    idt[0xF0].type_attr = 0x8E;
    idt[0xF0].offset_mid = (addr >> 16) & 0xFFFF;
    idt[0xF0].offset_hi = (addr >> 32) & 0xFFFFFFFF;
    idt[0xF0].zero = 0;
    unsigned long taddr = irq_stub_table[49];
    idt[0xF1].offset_lo = taddr & 0xFFFF;
    idt[0xF1].selector = 0x08;
    idt[0xF1].ist = 0;
    idt[0xF1].type_attr = 0x8E;
    idt[0xF1].offset_mid = (taddr >> 16) & 0xFFFF;
    idt[0xF1].offset_hi = (taddr >> 32) & 0xFFFFFFFF;
    idt[0xF1].zero = 0;
    *(unsigned long *)(shim_state + 6300) = 1;
    int ap_index = 0;
    for (int i = 0; i < nids && ap_index < 4; i++) {
        if (ids[i] == bsp_id) continue;
        unsigned char *tramp = (unsigned char *)0x8000;
        unsigned long size = ap_trampoline_end - ap_trampoline_start;
        for (unsigned long j = 0; j < size; j++) tramp[j] = ap_trampoline_start[j];
        extern unsigned char boot_pml4[];
        *(unsigned long *)(tramp + 0x1D0) = (unsigned long)boot_pml4;
        *(unsigned long *)(tramp + 0x1D8) =
            (unsigned long)(ap_stacks[ap_index] + sizeof ap_stacks[ap_index]);
        *(unsigned long *)(tramp + 0x1E0) = (unsigned long)ap_main;
        *(unsigned short *)(tramp + 0x1E8) = sizeof idt - 1;
        *(unsigned long *)(tramp + 0x1EA) = (unsigned long)idt;
        *(unsigned short *)(tramp + 0x1F8) = sizeof gdt - 1;
        *(unsigned long *)(tramp + 0x1FA) = (unsigned long)gdt;
        lapic_icr(ids[i], 0x4500);            /* INIT */
        delay_ticks(1);
        lapic_icr(ids[i], 0x4608);            /* SIPI vector 0x08 */
        delay_ticks(1);
        lapic_icr(ids[i], 0x4608);
        delay_ticks(5);
        ap_index++;
    }
    delay_ticks(20);
    return *(unsigned long *)(shim_state + 6300);
}
unsigned long shim_cr2(void) {
    unsigned long v;
    __asm__ volatile("mov %%cr2, %0" : "=r"(v));
    return v;
}
static void ioapic_write(unsigned int reg, unsigned int val) {
    volatile unsigned int *base =
        (volatile unsigned int *)(unsigned long)*(unsigned long *)(shim_state + 102656);
    base[0] = reg;
    base[4] = val;
}
unsigned long shim_ioapic_init(void) {
    unsigned long addr = *(unsigned long *)(shim_state + 102656);
    unsigned long gsi = *(unsigned long *)(shim_state + 102664);
    if (!addr) return 0;
    /* Route IRQ0 timer -> vec32, IRQ1 keyboard -> vec33, dest BSP LAPIC 0.
     * Redirection entry: vector, fixed, physical, edge, unmasked. */
    for (int irq = 0; irq < 2; irq++) {
        unsigned long pin = *(unsigned long *)(shim_state + 102680 + irq * 8);
        pin = pin ? pin - 1 : (unsigned long)irq;
        unsigned int reg = 0x10 + 2 * (unsigned int)(gsi + pin);
        ioapic_write(reg + 1, 0);                    /* dest APIC 0 */
        ioapic_write(reg, 32 + irq);                 /* vector, unmasked */
    }
    /* Mask PIC entirely and LAPIC LINT0 ExtINT. */
    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);
    lapic_write(0x350, 0x10000);
    *(unsigned long *)(shim_state + 102672) = 1;
    return addr;
}
unsigned long shim_smp_ipi(void) {
    lapic_icr(0, 0xC40F0);                    /* all excluding self, vec F0 */
    delay_ticks(5);
    return *(unsigned long *)(shim_state + 6340);
}


extern unsigned long blood_last_trap_code(void);
void shim_trap_check(void) {
    unsigned long code = blood_last_trap_code();
    if (code) {
        shim_serial_putc('T'); shim_serial_putc('R'); shim_serial_putc('A');
        shim_serial_putc('P'); shim_serial_putc(' ');
        shim_serial_putc("0123456789abcdef"[(code >> 4) & 15]);
        shim_serial_putc("0123456789abcdef"[code & 15]);
        shim_serial_putc('\n');
    }
}

void shim_blit_wallpaper(unsigned long pitch, unsigned long width,
                         unsigned long height, unsigned long bpp,
                         unsigned long swap) {
    unsigned char *fb = (unsigned char *)(*(unsigned long *)(shim_state + 592));
    if (!fb) return;
    unsigned long bytes = bpp / 8;
    for (unsigned long y = 0; y < height; y++) {
        unsigned long sy = y * 400 / height;
        for (unsigned long x = 0; x < width; x++) {
            unsigned long sx = x * 640 / width;
            unsigned char *s = wallpaper_raw + (sy * 640 + sx) * 3;
            unsigned char *d = fb + y * pitch + x * bytes;
            if (!swap) { d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
            else { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
            if (bytes == 4) d[3] = 0;
        }
    }
}
extern unsigned char login_raw[];
extern unsigned char desktop_raw[];
extern unsigned char files_raw[];
extern unsigned char clean_raw[];
void shim_blit_screen(unsigned long id, unsigned long pitch, unsigned long width,
                      unsigned long height, unsigned long bpp, unsigned long swap) {
    unsigned char *fb = (unsigned char *)(*(unsigned long *)(shim_state + 592));
    unsigned char *src = id == 0 ? login_raw : id == 1 ? desktop_raw : id == 3 ? clean_raw : files_raw;
    if (!fb) return;
    unsigned long bytes = bpp / 8;
    for (unsigned long y = 0; y < height; y++) {
        unsigned long sy = y * 800 / height;
        for (unsigned long x = 0; x < width; x++) {
            unsigned long sx = x * 1280 / width;
            unsigned char *s = src + (sy * 1280 + sx) * 3;
            unsigned char *d = fb + y * pitch + x * bytes;
            if (!swap) { d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
            else { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
            if (bytes == 4) d[3] = 0;
        }
    }
}
