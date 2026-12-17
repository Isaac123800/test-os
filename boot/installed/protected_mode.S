.intel_syntax noprefix
.code16

.section .text
.global enter_protected_mode

enter_protected_mode:
    cli

    /* Load the Global Descriptor Table. */
    lgdt [gdt_descriptor]

    /* Enable protected mode. */
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    /* Far jump to reload CS. */
    .byte 0x66, 0xEA
    .long protected_mode_entry
    .word 0x08

.code32

protected_mode_entry:
    /* Load our data segment selectors. */
    mov ax, 0x10

    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    /* Set a protected-mode stack. */
    mov esp, 0x90000

    /* Return to the caller's next stage. */
    ret

.align 8

gdt_start:

    /* Null descriptor. */
    .quad 0x0000000000000000

    /* 32-bit code segment. */
    .quad 0x00CF9A000000FFFF

    /* 32-bit data segment. */
    .quad 0x00CF92000000FFFF

gdt_end:

gdt_descriptor:
    .word gdt_end - gdt_start - 1
    .long gdt_start
