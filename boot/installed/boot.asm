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

    ; Check BIOS extended disk support.
    mov ah, 0x41
    mov bx, 0x55AA
    mov dl, [boot_drive]
    int 0x13
    jc extensions_error

    cmp bx, 0xAA55
    jne extensions_error

    test cx, 1
    jz extensions_error

    ; Read Stage 2 from LBA 1.
    mov si, disk_packet
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    jmp 0x0000:0x8000

extensions_error:
    mov si, extensions_message
    call print
    jmp halt

disk_error:
    mov [error_code], ah
    mov si, disk_message
    call print
    mov al, [error_code]
    call print_hex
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

extensions_message db 'BIOS extensions unavailable!', 0
disk_message db 'Disk read failed: 0x', 0

align 4
disk_packet:
    db 0x10, 0
    dw 8
    dw 0x8000
    dw 0
    dq 1

times 510 - ($ - $$) db 0
dw 0xAA55
