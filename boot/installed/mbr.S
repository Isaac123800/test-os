.intel_syntax noprefix
.code16

.section .text
.global _start

_start:
    cli

    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00

    cld
    sti

    mov byte ptr [boot_drive], dl

    /* Find the active FAT32 partition. */
    mov si, 0x7DBE
    mov cx, 4

find_partition:
    cmp byte ptr [si], 0x80
    je check_type

    add si, 16
    loop find_partition

    jmp boot_error

check_type:
    cmp byte ptr [si + 4], 0x0C
    jne boot_error

    /* Read the partition start LBA. */
    mov eax, dword ptr [si + 8]

    /* Stage 2 begins at partition-relative sector 8. */
    add eax, 8

    mov dword ptr [disk_packet_lba], eax

    /* Prepare BIOS Extended Disk Read packet. */
    mov word ptr [disk_packet_count], 24
    mov word ptr [disk_packet_offset], 0x8000
    mov word ptr [disk_packet_segment], 0

    mov si, offset disk_packet
    mov dl, byte ptr [boot_drive]
    mov ah, 0x42
    int 0x13

    jc boot_error

    /* Jump to Stage 2 at physical address 0x8000. */
    mov dl, byte ptr [boot_drive]
    .byte 0xEA
    .word 0x8000
    .word 0x0000

boot_error:
    mov si, offset error_message

print_error:
    lodsb
    test al, al
    jz halt

    mov ah, 0x0E
    mov bh, 0
    int 0x10
    jmp print_error

halt:
    cli
    hlt
    jmp halt

boot_drive:
    .byte 0

error_message:
    .asciz "TEST-OS: Boot error!"

.align 4

disk_packet:
    .byte 0x10
    .byte 0
disk_packet_count:
    .word 1
disk_packet_offset:
    .word 0
disk_packet_segment:
    .word 0
disk_packet_lba:
    .long 0
    .long 0

/* MBR partition table begins at byte 446. */
.org 446
.space 64

/* BIOS boot signature. */
.word 0xAA55
