/* Host-test stub for the serial symbol the kernel imports.
 * In the real kernel this is provided by boot/shim.c (COM1). */
#include <stdio.h>
void shim_serial_putc(unsigned long c) { putchar((int)c); }
unsigned long shim_inb(unsigned long port) { (void)port; return 0; }
void shim_outb(unsigned long port, unsigned long val) { (void)port; (void)val; }
void shim_pause(void) {}
void shim_cli(void) {}
void shim_sti(void) {}
unsigned long shim_heap_total(void) { return 0; }
unsigned long shim_heap_free(void) { return 0; }

unsigned long shim_paging_activate(unsigned long pml4) { (void)pml4; return 0; }
unsigned long shim_inl(unsigned long port) { (void)port; return 0xFFFFFFFFUL; }
void shim_outl(unsigned long port, unsigned long val) { (void)port; (void)val; }
void shim_task_sleep(unsigned long ticks) { (void)ticks; }
void shim_task_yield(void) {}
unsigned long shim_spawn_task(unsigned long id) { (void)id; return 0; }

unsigned long shim_inw(unsigned long port) { (void)port; return 0xFFFFUL; }
void shim_outw(unsigned long port, unsigned long val) { (void)port; (void)val; }

unsigned long shim_spawn_user(unsigned long e, unsigned long s, unsigned long id, unsigned long c, unsigned long p) { (void)e; (void)s; (void)id; (void)c; (void)p; return 0; }
void shim_set_kernel_stack(unsigned long slot) { (void)slot; }
unsigned long shim_redirect_putc(unsigned long c) { (void)c; return 0; }
void shim_set_fs_base(unsigned long b) { (void)b; }
unsigned long shim_smp_init(void) { return 1; }
unsigned long shim_smp_ipi(void) { return 0; }
unsigned long shim_work_submit(unsigned long t, unsigned long a) { (void)t; (void)a; return 999; }
unsigned long shim_work_done(unsigned long id) { (void)id; return 1; }
unsigned long shim_work_result(unsigned long id) { (void)id; return 0; }
unsigned long shim_work_cpu(unsigned long id) { (void)id; return 0; }
unsigned long shim_work_clear(void) { return 0; }
unsigned long shim_cr2(void) { return 0; }
unsigned long shim_cpu_id(void) { return 0; }
unsigned long shim_current_slot(void) { return 0; }
void shim_lapic_eoi(void) {}
unsigned long shim_ioapic_init(void) { return 0; }
void shim_blit_wallpaper(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e){(void)a;(void)b;(void)c;(void)d;(void)e;}

void shim_blit_screen(unsigned long a,unsigned long b,unsigned long c,unsigned long d,unsigned long e,unsigned long f){}
