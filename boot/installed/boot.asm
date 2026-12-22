BITS 16
ORG 0x7C00

STAGE2_SEG equ 0x0800
STAGE2_SECTORS equ 16
BUFFER_SEG equ 0x0A00
KERNEL_LOAD_SEG equ 0x1000

; ==================================================
; STAGE 1: MBR
; ==================================================

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    cld

    mov [boot_drive], dl

    mov ah, 0x41
    mov bx, 0x55AA
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    cmp bx, 0xAA55
    jne disk_error
    test cx, 1
    jz disk_error

    mov si, disk_packet
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    mov dl, [boot_drive]
    jmp STAGE2_SEG:0x0000

disk_error:
    mov si, error_message

disk_error_print:
    lodsb
    test al, al
    jz disk_error_halt
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp disk_error_print

disk_error_halt:
    cli
    hlt
    jmp disk_error_halt

boot_drive db 0
error_message db 'Boot payload read failed.', 0

align 4
disk_packet:
    db 0x10, 0
    dw STAGE2_SECTORS
    dw 0
    dw STAGE2_SEG
    dq 1

times 446 - ($ - $$) db 0
times 64 db 0
dw 0xAA55

; ==================================================
; STAGE 2: TESTFS LOADER
; ==================================================

payload_start:

BITS 16

payload_entry:
    cli
    cld

    mov ax, cs
    mov ds, ax
    mov es, ax

    mov [drive_number - payload_start], dl

    mov si, msg_start - payload_start
    call print_string

    ; Read first partition start LBA.
    xor ax, ax
    mov es, ax
    mov eax, [es:0x7DC6]

    test eax, eax
    jz error_partition

    mov [partition_start - payload_start], eax

    ; Read superblock.
    mov word [dap_segment - payload_start], BUFFER_SEG
    mov word [dap_offset - payload_start], 0
    mov eax, [partition_start - payload_start]
    call read_sector
    jc error_disk

    mov ax, BUFFER_SEG
    mov es, ax

    ; Validate TESTFS01.
    xor di, di
    mov si, magic_expected - payload_start
    mov cx, 8
    repe cmpsb
    jne error_filesystem

    cmp dword [es:8], 1
    jne error_filesystem
    cmp dword [es:12], 512
    jne error_filesystem
    cmp dword [es:16], 4
    jne error_filesystem

    ; Save filesystem metadata.
    mov eax, [es:24]
    mov [total_clusters - payload_start], eax

    mov eax, [es:28]
    mov [allocation_start - payload_start], eax

    mov eax, [es:36]
    mov [data_start - payload_start], eax

    mov eax, [es:40]
    test eax, eax
    jz error_filesystem

    ; Calculate root directory LBA.
    dec eax
    shl eax, 2
    add eax, [data_start - payload_start]
    add eax, [partition_start - payload_start]
    mov [root_lba - payload_start], eax

    ; Read four root-directory sectors.
    mov word [dap_segment - payload_start], BUFFER_SEG
    mov word [dap_offset - payload_start], 0

    mov eax, [root_lba - payload_start]
    call read_sector
    jc error_disk

    mov word [dap_offset - payload_start], 512
    mov eax, [root_lba - payload_start]
    inc eax
    call read_sector
    jc error_disk

    mov word [dap_offset - payload_start], 1024
    mov eax, [root_lba - payload_start]
    add eax, 2
    call read_sector
    jc error_disk

    mov word [dap_offset - payload_start], 1536
    mov eax, [root_lba - payload_start]
    add eax, 3
    call read_sector
    jc error_disk

    ; Search 32 directory entries.
    mov ax, BUFFER_SEG
    mov es, ax
    xor di, di
    mov bp, 32

search_directory:
    push di
    push bp

    mov si, kernel_name - payload_start
    mov cx, 10
    repe cmpsb

    pop bp
    pop di

    je found_kernel

    add di, 64
    dec bp
    jnz search_directory

    jmp error_kernel

found_kernel:
    cmp byte [es:di + 56], 1
    jne error_kernel

    mov eax, [es:di + 48]
    test eax, eax
    jz error_kernel

    ; Keep the temporary load buffer within a safe range.
    cmp eax, 0x40000
    ja error_kernel

    mov [kernel_size - payload_start], eax
    mov [remaining - payload_start], eax

    mov eax, [es:di + 52]
    mov [kernel_cluster - payload_start], eax

    ; ==================================================
    ; FOLLOW TESTFS ALLOCATION CHAIN
    ; ==================================================

load_next_cluster:
    mov eax, [kernel_cluster - payload_start]

    cmp eax, 2
    jb error_chain

    cmp eax, [total_clusters - payload_start]
    jae error_chain

    ; Allocation table byte offset = cluster * 4.
    mov ebx, eax
    shl eax, 2

    mov ebx, eax
    and ebx, 511
    mov [allocation_offset - payload_start], bx

    shr eax, 9
    add eax, [allocation_start - payload_start]
    add eax, [partition_start - payload_start]

    ; Read the allocation-table sector.
    mov word [dap_segment - payload_start], BUFFER_SEG
    mov word [dap_offset - payload_start], 0
    call read_sector
    jc error_disk

    ; Read next cluster number.
    mov ax, BUFFER_SEG
    mov es, ax
    mov bx, [allocation_offset - payload_start]
    mov eax, [es:bx]
    mov [next_cluster - payload_start], eax

    ; Calculate current cluster's first data LBA.
    mov eax, [kernel_cluster - payload_start]
    dec eax
    shl eax, 2
    add eax, [data_start - payload_start]
    add eax, [partition_start - payload_start]

    mov [current_lba - payload_start], eax

    ; Destination starts at physical 0x10000.
    ; Each sector advances the segment by 0x20.
    mov word [load_segment - payload_start], KERNEL_LOAD_SEG

    mov cx, 4

load_cluster_sector:
    mov eax, [current_lba - payload_start]

    mov word [dap_segment - payload_start], 0
    mov ax, [load_segment - payload_start]
    mov [dap_segment - payload_start], ax
    mov word [dap_offset - payload_start], 0

    mov eax, [current_lba - payload_start]
    call read_sector
    jc error_disk

    inc dword [current_lba - payload_start]
    add word [load_segment - payload_start], 0x20

    loop load_cluster_sector

    ; Account for this 2048-byte cluster.
    cmp dword [remaining - payload_start], 2048
    jbe final_cluster

    sub dword [remaining - payload_start], 2048

    ; More clusters are required.
    mov eax, [next_cluster - payload_start]

    cmp eax, 2
    jb error_chain

    cmp eax, [total_clusters - payload_start]
    jae error_chain

    mov [kernel_cluster - payload_start], eax
    jmp load_next_cluster

final_cluster:
    cmp dword [next_cluster - payload_start], 0xFFFFFFFF
    jne error_chain

    ; Kernel is now in memory at physical 0x10000.
    mov si, msg_loaded - payload_start
    call print_string

    mov ebp, [kernel_size - payload_start]

    ; ==================================================
    ; ENABLE A20
    ; ==================================================

    in al, 0x92
    and al, 0xFE
    or al, 0x02
    out 0x92, al

    ; ==================================================
    ; ENTER PROTECTED MODE
    ; ==================================================

    cli
    lgdt [gdt_descriptor - payload_start]

    mov eax, cr0
    or eax, 1
    mov cr0, eax

    ; Far jump to 32-bit code segment.
    db 0x66, 0xEA
    dd 0x8000 + (protected_entry - payload_start)
    dw 0x08

; ==================================================
; 32-BIT PROTECTED MODE
; ==================================================

BITS 32

protected_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov dword [0xB8000], 0x0F520F50
    mov dword [0xB8004], 0x0F200F4F

    mov esp, 0x90000
    cld

    ; Copy kernel from 0x10000 to 0x100000.
    mov esi, 0x10000
    mov edi, 0x100000
    mov ecx, ebp
    rep movsb

    ; Diagnostic: kernel copy completed.
    mov dword [0xB8000], 0x0F430F43
    mov dword [0xB8004], 0x0F590F50

    ; Enter the kernel.
    mov eax, 0x100000
    jmp eax

; ==================================================
; BACK TO 16-BIT ASSEMBLY DATA / ROUTINES
; ==================================================

BITS 16

read_sector:
    push ds
    push es
    pushad

    mov [dap_lba - payload_start], eax
    mov word [dap_count - payload_start], 1

    mov si, dap - payload_start
    mov ah, 0x42
    mov dl, [drive_number - payload_start]
    int 0x13

    setc byte [read_error - payload_start]

    popad
    pop es
    pop ds

    cmp byte [read_error - payload_start], 0
    jne read_failed

    clc
    ret

read_failed:
    stc
    ret

print_string:
    lodsb
    test al, al
    jz print_done

    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp print_string

print_done:
    ret

error_partition:
    mov si, msg_partition_error - payload_start
    call print_string
    jmp loader_halt

error_disk:
    mov si, msg_disk_error - payload_start
    call print_string
    jmp loader_halt

error_filesystem:
    mov si, msg_fs_error - payload_start
    call print_string
    jmp loader_halt

error_kernel:
    mov si, msg_kernel_error - payload_start
    call print_string
    jmp loader_halt

error_chain:
    mov si, msg_chain_error - payload_start
    call print_string
    jmp loader_halt

loader_halt:
    cli
    hlt
    jmp loader_halt

; ==================================================
; DATA
; ==================================================

drive_number:
    db 0

read_error:
    db 0

partition_start:
    dd 0

root_lba:
    dd 0

data_start:
    dd 0

allocation_start:
    dd 0

total_clusters:
    dd 0

kernel_size:
    dd 0

remaining:
    dd 0

kernel_cluster:
    dd 0

next_cluster:
    dd 0

current_lba:
    dd 0

allocation_offset:
    dw 0

load_segment:
    dw 0

magic_expected:
    db 'TESTFS01'

kernel_name:
    db 'KERNEL.BIN'

msg_start:
    db 'test-os loader started.', 13, 10, 0

msg_loaded:
    db 'Kernel loaded. Entering protected mode...', 13, 10, 0

msg_partition_error:
    db 'No valid partition.', 13, 10, 0

msg_disk_error:
    db 'Disk read failed.', 13, 10, 0

msg_fs_error:
    db 'Invalid testFS filesystem.', 13, 10, 0

msg_kernel_error:
    db 'KERNEL.BIN missing or invalid.', 13, 10, 0

msg_chain_error:
    db 'Invalid kernel allocation chain.', 13, 10, 0

align 8

gdt_start:
    dq 0x0000000000000000
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd 0x8000 + (gdt_start - payload_start)

align 4

dap:
    db 0x10, 0
dap_count:
    dw 1
dap_offset:
    dw 0
dap_segment:
    dw BUFFER_SEG
dap_lba:
    dq 0

; Payload must be exactly 16 sectors.
times 512 + (STAGE2_SECTORS * 512) - ($ - $$) db 0
