BITS 16
ORG 0x7C00

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    cld

    mov [boot_drive], dl

    ; Load Stage 2: disk sectors 1–8.
    mov word [disk_packet], 16
    mov word [disk_packet + 2], 0x8000
    mov word [disk_packet + 4], 0
    mov dword [disk_packet + 8], 1
    mov dword [disk_packet + 12], 0

    mov si, disk_packet
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    jmp 0x0000:0x8000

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
error_message db 'TEST-OS: Stage 2 read failed!', 0

align 4
disk_packet:
    db 0x10, 0
    dw 16
    dw 0
    dw 0x8000
    dq 1

times 510 - ($ - $$) db 0
dw 0xAA55
