.section .text
.global yn_enter_user
.type yn_enter_user,@function
yn_enter_user:
    /* Save the kernel continuation; syscall exit returns here. */
    movq %rsp, yn_user_kernel_rsp(%rip)
    xorq %rax, %rax
    movw $0x1b, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    pushq %rax
    pushq %rsi
    pushfq
    popq %rax
    andq $~0x200, %rax
    pushq %rax
    xorq %rax, %rax
    movw $0x23, %ax
    pushq %rax
    pushq %rdi
    xorq %rdi, %rdi
    xorq %rsi, %rsi
    iretq
.size yn_enter_user,.-yn_enter_user

.global yn_int80_stub
.type yn_int80_stub,@function
yn_int80_stub:
    cld
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, %rbx
    movq %rsp, %rdi
    andq $-16, %rsp
    call yn_user_syscall_dispatch
    movq %rbx, %rsp
    cmpb $0, yn_user_exit_requested(%rip)
    jne 1f
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax
    iretq
1:
    movq yn_user_kernel_rsp(%rip), %rsp
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    ret
.size yn_int80_stub,.-yn_int80_stub

.section .bss
.align 8
.global yn_user_exit_requested
yn_user_exit_requested:
    .byte 0
.align 8
.global yn_user_kernel_rsp
yn_user_kernel_rsp:
    .quad 0
.section .note.GNU-stack,"",@progbits
