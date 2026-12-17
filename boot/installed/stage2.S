.intel_syntax noprefix
.code16

.section .text
.global stage2_start

stage2_start:
    cli

    /* Set up real-mode segments. */
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7A00

    cld
    sti

    /* Save BIOS boot drive. */
    mov byte ptr [boot_drive], dl

    /* Display startup message. */
    mov si, offset stage2_message

print_message:
    lodsb

    test al, al
    jz stage2_ready

    mov ah, 0x0E
    mov bh, 0
    int 0x10

    jmp print_message

stage2_ready:
    cli

halt:
    hlt
    jmp halt

boot_drive:
    .byte 0

stage2_message:
    .asciz "TEST-OS Stage 2 loaded!"

