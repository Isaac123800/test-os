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

    ; Read 8 sectors from LBA 1 to 0000:8000.
    mov si, disk_packet
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    ; Transfer control to Stage 2.
    jmp 0x0000:0x8000

disk_error:
    mov [error_code], ah

    mov si, error_message
    call print

    mov al, [error_code]
    call print_hex

    jmp halt

print_hex:
    mov ah, al
    shr al, 4
    call print_digit

    mov al, ah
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
    dw 8
    dw 0x8000
    dw 0
    dq 1

times 510 - ($ - $$) db 0
dw 0xAA55
