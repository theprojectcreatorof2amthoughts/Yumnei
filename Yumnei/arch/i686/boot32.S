/* Multiboot2 32-bit protected-mode entry for Yumnei V2.1 i686. */
.set MB2_MAGIC, 0xe85250d6
.set MB2_ARCH, 0
.set MB2_LENGTH, mb2_header_end - mb2_header_start
.set MB2_CHECKSUM, -(MB2_MAGIC + MB2_ARCH + MB2_LENGTH)

.section .multiboot,"a"
.align 8
mb2_header_start:
    .long MB2_MAGIC
    .long MB2_ARCH
    .long MB2_LENGTH
    .long MB2_CHECKSUM
    .short 0
    .short 0
    .long 8
mb2_header_end:

.section .text
.code32
.global _start32
.type _start32,@function
.extern kernel32_main

_start32:
    cli
    cld
    movl %eax, boot_magic
    movl %ebx, boot_info
    lgdt gdt_descriptor
    ljmp $0x08, $segments_ready

segments_ready:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $boot_stack_top, %esp
    andl $-16, %esp

    pushl boot_info
    pushl boot_magic
    call kernel32_main
    addl $8, %esp

halt_loop:
    cli
    hlt
    jmp halt_loop

.align 8
gdt:
    .quad 0
    .quad 0x00CF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt_end:
gdt_descriptor:
    .word gdt_end - gdt - 1
    .long gdt

.section .bss
.align 16
boot_magic:
    .long 0
boot_info:
    .long 0
.align 16
boot_stack:
    .skip 16384
boot_stack_top:
