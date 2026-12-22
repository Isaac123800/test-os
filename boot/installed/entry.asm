BITS 32

SECTION .text

GLOBAL _start
EXTERN kernel_main
EXTERN __bss_start
EXTERN __bss_end

_start:
    cli
    cld

    mov word [0xB8000], 0x0F4B

    ; Clear the BSS section.
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    ; Set up the kernel stack.
    mov esp, stack_top
    xor ebp, ebp

    call kernel_main

halt:
    cli
    hlt
    jmp halt

SECTION .bss
ALIGN 16

stack_bottom:
    resb 16384
stack_top:
