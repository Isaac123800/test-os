BITS 16
ORG 0x7C00

; test-os installed bootloader
; Stage 1: BIOS boot sector
; Stage 2 will be added to this same source.

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    cld

    mov [boot_drive], dl

    ; Save boot drive and reset disk system.
    xor ah, ah
    int 0x13

    ; Enable A20.
    in al, 0x92
    or al, 2
    out 0x92, al

    ; Display startup message.
    mov si, message
    call print

    ; Stage 2 is not installed yet.
    mov si, missing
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
    mov bx, 0x0007
    int 0x10
    jmp print
.done:
    ret

boot_drive db 0

message db 'test-os bootloader', 13, 10, 0
missing db 'Stage 2 not installed yet.', 13, 10, 0

times 510 - ($ - $$) db 0
dw 0xAA55
