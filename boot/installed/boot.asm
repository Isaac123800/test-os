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

    ; BIOS extended disk read: sectors 1–8.
    mov si, disk_packet
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    ; Stage 2 is loaded at 0000:8000.
    jmp 0x0000:0x8000

disk_error:
    mov [error_code], ah

    mov si, error_message
    call print

    mov al, [error_code]
    call print_hex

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

print_hex:
    push ax
    shr al, 4
    call print_digit
    pop ax
    and al, 0x0F
    call print_digit
    ret

print_digit:
    cmp al, 9
    jbe .number
    add al, 55
    jmp .output

.number:
    add al, '0'

.output:
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    ret

boot_drive db 0
error_code db 0

error_message db 'TEST-OS: Disk read failed. BIOS error: 0x', 0

align 4

disk_packet:
    db 0x10, 0
    dw 8
    dw 0x8000
    dw 0
    dq 1

times 510 - ($ - $$) db 0
dw 0xAA55
