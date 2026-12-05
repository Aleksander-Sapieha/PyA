global _start
extern main

section .text
_start:
    xor ebp, ebp
    call main
    mov edi, eax
    mov eax, 60
    syscall
    ud2

section .note.GNU-stack noalloc noexec nowrite progbits
