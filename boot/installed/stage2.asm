BITS 16
ORG 0x8000

start:
    xor ax, ax
    mov ds, ax
    mov si, message

.print:
    lodsb
    test al, al
    jz .halt

    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp .print

.halt:
    cli
    hlt
    jmp .halt

message db 'TEST-OS Stage 2 loaded successfully!', 0
