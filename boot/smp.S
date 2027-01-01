/* AP trampoline: copied to physical 0x8000, SIPI vector 0x08.
 * Data fields patched by shim_smp_init at fixed offsets:
 *   +0x1D0 cr3, +0x1D8 stack, +0x1E0 ap_main, +0x1E8 idtr, +0x1F8 gdtr */
.section .rodata
.global ap_trampoline_start
.global ap_trampoline_end
ap_trampoline_start:
.code16
    cli
    xor %ax, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    lgdt 0x81C0
    mov %cr0, %eax
    or $1, %eax
    mov %eax, %cr0
    ljmp $0x18, $0x8020
.org 0x20
.code32
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov 0x81D0, %eax
    mov %eax, %cr3
    mov %cr4, %eax
    or $0x620, %eax            /* PAE + OSFXSR + OSXMMEXCPT */
    mov %eax, %cr4
    mov $0xC0000080, %ecx
    rdmsr
    or $0x900, %eax            /* LME + NXE */
    wrmsr
    mov %cr0, %eax
    or $0x80010001, %eax       /* PE + WP + PG */
    mov %eax, %cr0
    ljmp $0x08, $0x8060
.org 0x60
.code64
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov 0x81D8, %rsp
    and $-16, %rsp
    lgdt 0x81F8
    lidt 0x81E8
    mov 0x81E0, %rax
    call *%rax
1:  cli
    hlt
    jmp 1b
.org 0x100
    .quad 0                                    /* null */
    .quad 0x00AF9A000000FFFF                   /* 0x08 code64 */
    .quad 0x00CF92000000FFFF                   /* 0x10 data */
    .quad 0x00CF9A000000FFFF                   /* 0x18 code32 */
.org 0x1C0
    .word 0x1F                                 /* gdtr limit */
    .long 0x8100                               /* gdtr base */
    .word 0
.org 0x1D0
    .quad 0                                    /* cr3 */
    .quad 0                                    /* stack */
    .quad 0                                    /* ap_main */
    .word 0                                    /* idtr limit */
    .quad 0                                    /* idtr base */
    .word 0
    .quad 0                                    /* gdtr kernel limit+base packed by shim */
ap_trampoline_end:
