/* Real setjmp/longjmp so Blood trap recovery through the @export wrapper
 * can actually unwind instead of halting. Layout: rbx, rbp, r12-r15, rsp, rip. */

.section .text
.global _setjmp
.type _setjmp, @function
_setjmp:
    mov %rbx, 0(%rdi)
    mov %rbp, 8(%rdi)
    mov %r12, 16(%rdi)
    mov %r13, 24(%rdi)
    mov %r14, 32(%rdi)
    mov %r15, 40(%rdi)
    lea 8(%rsp), %rax
    mov %rax, 48(%rdi)
    mov (%rsp), %rax
    mov %rax, 56(%rdi)
    xor %eax, %eax
    ret

.global __sigsetjmp
.type __sigsetjmp, @function
__sigsetjmp:
    jmp _setjmp

.global longjmp
.type longjmp, @function
longjmp:
    mov %esi, %eax
    test %eax, %eax
    jne 1f
    mov $1, %eax
1:  mov 0(%rdi), %rbx
    mov 8(%rdi), %rbp
    mov 16(%rdi), %r12
    mov 24(%rdi), %r13
    mov 32(%rdi), %r14
    mov 40(%rdi), %r15
    mov 48(%rdi), %rsp
    jmp *56(%rdi)

.global _longjmp
.type _longjmp, @function
_longjmp:
    jmp longjmp
