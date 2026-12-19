BITS 16
ORG 0x7C00

STAGE2_SEG equ 0x0800
STAGE2_SECTORS equ 16

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    cld

    mov [boot_drive], dl

    ; Check BIOS LBA extensions.
    mov ah, 0x41
    mov bx, 0x55AA
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    cmp bx, 0xAA55
    jne disk_error

    test cx, 1
    jz disk_error

    ; Read Stage 2 from LBAs 1-16.
    mov si, disk_packet
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    jmp STAGE2_SEG:0x0000

disk_error:
    mov si, error_message
    call print

halt:
    cli
    hlt
    jmp halt

print:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp print
.done:
    ret

boot_drive db 0
error_message db 'Stage 2 disk read failed.', 0

align 4
disk_packet:
    db 0x10
    db 0
    dw STAGE2_SECTORS
    dw 0x0000
    dw STAGE2_SEG
    dq 1

times 510 - ($ - $$) db 0
dw 0xAA55
