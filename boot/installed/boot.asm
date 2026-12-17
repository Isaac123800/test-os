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

    ; Enable A20 using the fast A20 gate.
    in al, 0x92
    or al, 2
    and al, 0xFE
    out 0x92, al

    ; Read the kernel slot from LBA 1.
    mov si, disk_packet
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    ; Load the Global Descriptor Table.
    cli
    lgdt [gdt_descriptor]

    ; Enter protected mode.
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    jmp dword 0x08:protected_mode

disk_error:
    mov si, error_message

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

BITS 32

protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov esp, 0x90000

    ; Copy the kernel to 1 MiB.
    mov esi, 0x10000
    mov edi, 0x100000
    mov ecx, 15360
    cld
    rep movsd

    ; Transfer control to the kernel.
    mov eax, 0x100000
    jmp eax

BITS 16

boot_drive:
    db 0

error_message:
    db 'TEST-OS: Disk read failed!', 0

align 4

disk_packet:
    db 0x10, 0
    dw 120
    dw 0
    dw 0x1000
    dq 1

align 8

gdt_start:
    dq 0
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

times 510 - ($ - $$) db 0
dw 0xAA55
