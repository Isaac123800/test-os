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

    ; Read sector 2 (CHS sector 2) into 0000:8000.
    mov ax, 0x0208
    mov bx, 0x8000
    mov cx, 0x0002
    mov dh, 0
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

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

halt:
    cli
    hlt
    jmp halt

boot_drive db 0
error_code db 0
error_message db 'CHS read failed: 0x', 0

times 510 - ($ - $$) db 0
dw 0xAA55
