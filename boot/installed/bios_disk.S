.intel_syntax noprefix
.code16

.section .text
.global bios_disk_read
.global bios_disk_set_drive

/*
    bios_disk_set_drive(unsigned char drive)

    Stores the BIOS drive number.
*/

bios_disk_set_drive:
    mov byte ptr [boot_drive], dl
    ret

/*
    bios_disk_read(unsigned int lba,
                   unsigned short count,
                   void* buffer)

    Parameters (32-bit C calling convention):
        [bp + 8]  = LBA
        [bp + 12] = sector count
        [bp + 16] = buffer offset

    Returns:
        1 = success
        0 = failure
*/

bios_disk_read:
    push bp
    mov bp, sp

    pusha
    push ds
    push es

    /* Set destination segment to zero. */
    xor ax, ax
    mov es, ax

    /* Build Disk Address Packet. */
    mov word ptr [disk_packet], 0x0010

    mov ax, word ptr [bp + 12]
    mov word ptr [disk_packet + 2], ax

    mov ax, word ptr [bp + 16]
    mov word ptr [disk_packet + 4], ax

    mov word ptr [disk_packet + 6], 0

    mov eax, dword ptr [bp + 8]
    mov dword ptr [disk_packet + 8], eax

    mov dword ptr [disk_packet + 12], 0

    mov si, offset disk_packet
    mov dl, byte ptr [boot_drive]

    mov ah, 0x42
    int 0x13

    jc disk_read_failed

    mov ax, 1
    jmp disk_read_finished

disk_read_failed:
    xor ax, ax

disk_read_finished:
    pop es
    pop ds
    popa

    pop bp
    ret

.section .bss
boot_drive:
    .byte 0

.align 4
disk_packet:
    .space 16
