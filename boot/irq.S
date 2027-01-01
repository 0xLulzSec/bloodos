/* Interrupt entry stubs: CPU exceptions 0-31, IRQs remapped to 32-47.
 * Each stub pushes (error, vector), saves all registers, aligns the stack,
 * and calls the Blood handler:
 *   blood_irq_handler(vector, error, state_ptr, state_len, vga_ptr, vga_len)
 * Interrupt gates keep IF=0 inside the handler, so no nesting. */

.section .text

.macro EXC_NOERR n
.global irq_stub_\n
irq_stub_\n:
    pushq $0
    pushq $\n
    jmp irq_common
.endm

.macro EXC_ERR n
.global irq_stub_\n
irq_stub_\n:
    pushq $\n
    jmp irq_common
.endm

.macro IRQ n
.global irq_stub_\n
irq_stub_\n:
    pushq $0
    pushq $\n
    jmp irq_common
.endm

EXC_NOERR 0
EXC_NOERR 1
EXC_NOERR 2
EXC_NOERR 3
EXC_NOERR 4
EXC_NOERR 5
EXC_NOERR 6
EXC_NOERR 7
EXC_ERR   8
EXC_NOERR 9
EXC_ERR   10
EXC_ERR   11
EXC_ERR   12
EXC_ERR   13
EXC_ERR   14
EXC_NOERR 15
EXC_NOERR 16
EXC_ERR   17
EXC_NOERR 18
EXC_NOERR 19
EXC_NOERR 20
EXC_ERR   21
EXC_NOERR 22
EXC_NOERR 23
EXC_NOERR 24
EXC_NOERR 25
EXC_NOERR 26
EXC_NOERR 27
EXC_NOERR 28
EXC_ERR   29
EXC_ERR   30
EXC_NOERR 31
IRQ 32
IRQ 33
IRQ 34
IRQ 35
IRQ 36
IRQ 37
IRQ 38
IRQ 39
IRQ 40
IRQ 41
IRQ 42
IRQ 43
IRQ 44
IRQ 45
IRQ 46
IRQ 47

irq_common:
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    /* stack now: [regs 15*8][vector][error][iret frame] */
    mov %rsp, %rbp
    and $-16, %rsp
    call shim_fs_enter
    mov 120(%rbp), %rdi            /* vector */
    mov 128(%rbp), %rsi            /* error */
    mov shim_state_ptr(%rip), %rdx
    mov shim_state_len(%rip), %rcx
    mov shim_vga_ptr(%rip), %r8
    mov shim_vga_len(%rip), %r9
    call blood_irq_handler
    /* Scheduler: timer (32) and yield (0x81) may switch tasks.
     * blood_schedule(saved_rsp, vector, state_ptr, state_len) -> next_rsp */
    mov 120(%rbp), %rax
    cmp $32, %rax
    je 1f
    cmp $129, %rax
    je 1f
    cmp $241, %rax
    je 1f
    cmp $14, %rax
    jne 2f
1:  mov %rbp, %rdi
    mov %rax, %rsi
    mov shim_state_ptr(%rip), %rdx
    mov shim_state_len(%rip), %rcx
    and $-16, %rsp
    call blood_schedule
    mov %rax, %rbp
2:  and $-16, %rsp
    call shim_fs_exit
    mov %rbp, %rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp                  /* vector + error */
    iretq

/* Stub address table for the IDT setup in shim.c */
.section .rodata
.global irq_stub_table
irq_stub_table:
    .quad irq_stub_0,  irq_stub_1,  irq_stub_2,  irq_stub_3
    .quad irq_stub_4,  irq_stub_5,  irq_stub_6,  irq_stub_7
    .quad irq_stub_8,  irq_stub_9,  irq_stub_10, irq_stub_11
    .quad irq_stub_12, irq_stub_13, irq_stub_14, irq_stub_15
    .quad irq_stub_16, irq_stub_17, irq_stub_18, irq_stub_19
    .quad irq_stub_20, irq_stub_21, irq_stub_22, irq_stub_23
    .quad irq_stub_24, irq_stub_25, irq_stub_26, irq_stub_27
    .quad irq_stub_28, irq_stub_29, irq_stub_30, irq_stub_31
    .quad irq_stub_32, irq_stub_33, irq_stub_34, irq_stub_35
    .quad irq_stub_36, irq_stub_37, irq_stub_38, irq_stub_39
    .quad irq_stub_40, irq_stub_41, irq_stub_42, irq_stub_43
    .quad irq_stub_44, irq_stub_45, irq_stub_46, irq_stub_47
    .quad irq_stub_ipi, irq_stub_lapic_timer

/* IPI stub (vector 0xF0): AP increments counter, LAPIC EOI in C. */
.section .text
.global irq_stub_ipi
irq_stub_ipi:
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %rbp
    mov %rsp, %rbp
    and $-16, %rsp
    call shim_ipi_handler
    mov %rbp, %rsp
    pop %rbp
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    iretq

/* LAPIC timer stub (vector 0xF1=241) on APs.
 * Idle AP: C tick/EOI only (no Blood export race with BSP).
 * User task on AP: common path so scheduler can preempt. */
.section .text
.global irq_stub_lapic_timer
irq_stub_lapic_timer:
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %rbp
    mov %rsp, %rbp
    and $-16, %rsp
    call shim_lapic_timer_tick
    mov %rbp, %rsp
    cmp $999, %rax
    jne 1f
    pop %rbp
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    iretq
1:  pop %rbp
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    pushq $0
    pushq $241
    jmp irq_common

/* Dispatch a saved task frame on an AP: ap_dispatch(frame_rsp) */
.global ap_dispatch
ap_dispatch:
    mov %rdi, %rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp
    iretq

/* Yield interrupt + task entry trampoline */
.section .text
.global irq_stub_129
irq_stub_129:
    pushq $0
    pushq $129
    jmp irq_common

.global task_trampoline
task_trampoline:
    /* rdi = task id (restored from fabricated register frame) */
    mov shim_state_ptr(%rip), %rsi
    mov shim_state_len(%rip), %rdx
    and $-16, %rsp
    call blood_task_main
3:  int $0x81
    jmp 3b

/* Syscall entry int 0x80: rax=num, rdi/rsi/rdx=args (Linux-style).
 * Calls blood_syscall(num, a, b, c, state_ptr, state_len) -> rax.
 * If the handler marked exit pending (state+704), switch tasks instead
 * of returning to the dead user task. */
.global irq_stub_128
irq_stub_128:
    pushq $0
    pushq $128
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    mov %rsp, %rbp
    and $-16, %rsp
    call shim_fs_enter
    mov 112(%rbp), %rdi            /* saved rax = syscall number */
    mov 72(%rbp), %rsi             /* saved rdi */
    mov 80(%rbp), %rdx             /* saved rsi */
    mov 88(%rbp), %rcx             /* saved rdx */
    mov shim_state_ptr(%rip), %r8
    mov shim_state_len(%rip), %r9
    sub $16, %rsp
    mov %rbp, (%rsp)               /* 7th arg: saved frame rsp */
    call blood_syscall
    add $16, %rsp
    mov %rax, %rbx
    and $-16, %rsp
    call shim_trap_check
    mov %rbx, %rax
    mov shim_state_ptr(%rip), %rcx
    cmpq $0, 704(%rcx)
    jne 5f                         /* blocking/exit: keep saved rax (retry) */
    mov %rax, 112(%rbp)            /* return value into saved rax */
    jmp 4f
5:  mov %rcx, %rax
    movq $0, 704(%rax)
    mov %rbp, %rdi
    mov $129, %rsi
    mov shim_state_ptr(%rip), %rdx
    mov shim_state_len(%rip), %rcx
    and $-16, %rsp
    call blood_schedule
    mov %rax, %rbp
4:  call shim_fs_exit
    mov %rbp, %rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp
    iretq
