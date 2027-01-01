/* BloodOS boot stub: Multiboot1 (32-bit protected mode) -> long mode -> Blood kernel.
 * This is the only assembly in the project; everything above it is Blood Lang.
 * The stub identity-maps the first 1 GiB with 2 MiB pages, sets up a stack,
 * enables SSE, then calls blood_kernel_main(vga_ptr, vga_len). */

.set MB_MAGIC, 0x1BADB002
.set MB_FLAGS, 0x00000003          /* page-align modules + memory info */

.section .multiboot, "a"
/* Multiboot2 header first (GRUB BIOS+UEFI ISO), then Multiboot1
 * (QEMU -kernel direct boot). Both enter _start in 32-bit protected mode. */
.align 8
mb2_header:
.long 0xE85250D6
.long 0                            /* architecture: i386 protected mode */
.long mb2_header_end - mb2_header
.long -(0xE85250D6 + 0 + (mb2_header_end - mb2_header))
.align 8
.short 5                           /* framebuffer tag (optional) */
.short 1
.long 20
.long 0                            /* width: any */
.long 0                            /* height: any */
.long 0                            /* depth: any */
.align 8
.short 0                           /* end tag */
.short 0
.long 8
mb2_header_end:

.align 4
.long MB_MAGIC
.long MB_FLAGS
.long -(MB_MAGIC + MB_FLAGS)

.section .text
.code32
.global _start
.type _start, @function
_start:
    mov $stack_top, %esp
    mov %eax, %esi                 /* multiboot magic */
    mov %ebx, %ebp                 /* multiboot info */

    /* Zero .bss + .tbss ourselves; do not rely on the bootloader. */
    mov $__bss_start, %edi
    mov $__bss_end, %ecx
    sub %edi, %ecx
    shr $2, %ecx
    xor %eax, %eax
    rep stosl
    /* NOTE: .tbss is NOT zeroed: it carries .tdata initial values
     * (Blood runtime budget deadlines start at MAX, not 0). The ELF
     * loader copies the section image; zeroing it traps heap_budget. */

    mov %esi, multiboot_magic
    mov %ebp, multiboot_info

    /* Zero the page tables (PML4 + PDPT + 4xPD = 6 pages). */
    mov $pml4, %edi
    xor %eax, %eax
    mov $6144, %ecx
    rep stosl

    /* Identity-map 4 GiB with 2 MiB pages (covers GOP framebuffer BARs). */
    mov $pdpt, %eax
    or $0x03, %eax
    mov %eax, pml4
    xor %ecx, %ecx
1:  mov %ecx, %eax
    shl $12, %eax
    add $pd, %eax
    or $0x03, %eax
    mov %eax, pdpt(,%ecx,8)
    inc %ecx
    cmp $4, %ecx
    jne 1b
    xor %ecx, %ecx
2:  mov %ecx, %eax
    shl $21, %eax
    or $0x83, %eax
    mov %eax, pd(,%ecx,8)
    inc %ecx
    cmp $2048, %ecx
    jne 2b

    /* CR4.PAE, CR3 = PML4, EFER.LME, CR0.PG|PE. */
    mov %cr4, %eax
    or $0x20, %eax
    mov %eax, %cr4
    mov $pml4, %eax
    mov %eax, %cr3
    mov $0xC0000080, %ecx
    rdmsr
    or $0x100, %eax
    wrmsr
    mov %cr0, %eax
    or $0x80000001, %eax
    mov %eax, %cr0

    lgdt gdt64_ptr
    ljmp $0x08, $long_mode

.code64
long_mode:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov %ax, %fs
    mov %ax, %gs
    mov $stack_top, %rsp
    and $-16, %rsp

    /* Blood objects use TLS local-exec model (variant II): cells sit below
     * the thread pointer, so FS base = end of our static TLS block. */
    mov $__tbss_end, %rax
    mov %rax, (%rax)              /* TCB self-pointer: *TP == TP */
    mov %rax, %rdx
    shr $32, %rdx
    mov $0xC0000100, %ecx          /* IA32_FS_BASE */
    wrmsr

    /* Enable SSE (Blood generic codegen may use xmm registers). */
    mov %cr0, %rax
    and $~0x04, %rax              /* clear EM */
    or $0x02, %rax                /* set MP */
    mov %rax, %cr0
    mov %cr4, %rax
    or $0x600, %rax               /* OSFXSR | OSXMMEXCPT */
    mov %rax, %cr4

    /* blood_kernel_main(mut vga: [u8]) crosses the C ABI as (ptr, len). */
    call shim_thread_enter
    call shim_irq_init
    call shim_kernel_main

    mov %rax, %rdi
    call shim_after_kernel
    call shim_shell

2:  cli
    hlt
    jmp 2b

.section .rodata
.align 8
gdt64:
    .quad 0                        /* null */
    .quad 0x00AF9A000000FFFF       /* 64-bit code */
    .quad 0x00CF92000000FFFF       /* data */
gdt64_ptr:
    .word gdt64_ptr - gdt64 - 1
    .quad gdt64

.section .bss
.align 4096
.global boot_pml4
boot_pml4:
pml4: .skip 4096
pdpt: .skip 4096
pd:   .skip 16384
.align 16
.global stack_bottom
stack_bottom: .skip 65536
.global stack_top
stack_top:
.global multiboot_magic
multiboot_magic: .skip 4
.global multiboot_info
multiboot_info:  .skip 4

/* Native UEFI entry: already long mode, RDI=MB2 magic, RSI=MB2 info.
 * Set up stack, zero .bss, identity-map 4GiB, jump to long_mode. */
.section .text
.code64
.global efi_entry
efi_entry:
    cli
    mov $stack_top, %rsp
    and $-16, %rsp
    mov %edi, %r12d
    mov %esi, %r13d
    mov $__bss_start, %rdi
    mov $__bss_end, %rcx
    sub %rdi, %rcx
    shr $3, %rcx
    xor %eax, %eax
    rep stosq
    mov %r12d, multiboot_magic
    mov %r13d, multiboot_info
    mov $pml4, %rdi
    mov $3072, %ecx
    xor %eax, %eax
    rep stosq
    mov $pdpt, %rax
    or $0x03, %rax
    mov %rax, pml4
    xor %ecx, %ecx
1:  mov %ecx, %eax
    shl $12, %eax
    add $pd, %rax
    or $0x03, %rax
    mov %rax, pdpt(,%rcx,8)
    inc %ecx
    cmp $4, %ecx
    jne 1b
    xor %ecx, %ecx
2:  mov %ecx, %eax
    shl $21, %eax
    or $0x83, %rax
    mov %rax, pd(,%rcx,8)
    inc %ecx
    cmp $2048, %ecx
    jne 2b
    mov %cr4, %rax
    or $0x20, %rax
    mov %rax, %cr4
    mov $pml4, %rax
    mov %rax, %cr3
    lgdt gdt64_ptr
    pushq $0x08
    lea long_mode(%rip), %rax
    pushq %rax
    .byte 0x48, 0xCB
