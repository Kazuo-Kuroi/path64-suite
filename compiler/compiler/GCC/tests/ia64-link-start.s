// Linux IA-64 freestanding smoke-test entry. Exit with sum(19, 23).
.text
.align 16
.global _start
.proc _start
_start:
    alloc r2 = ar.pfs, 0, 0, 2, 0
    mov out0 = 19
    mov out1 = 23
    br.call.sptk.many b0 = sum
    mov out0 = r8
    mov r15 = 1025
    break 0x100000
.endp _start
.section .note.GNU-stack,"",@progbits
