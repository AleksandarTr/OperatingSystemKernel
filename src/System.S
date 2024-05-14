.global _turn_off
.global _interrupt_context_change

_turn_off:
    li x1, 0x5555
    li x2, 0x100000
    sw x1, 0(x2)
    ret

.align 4
_interrupt_context_change:
    sd x1, -8(sp)
    ld x1, _running_process

    .irp index, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
    sd x\index, (\index - 1) * 8(x1)
    .endr

    csrr x3, sepc
    sd x3, 31 * 8 (x1)

    ld x3, -8(sp)
    sd x3, 0(x1)

    ld x3, 16(x1)
    ld x1, 0(x1)

    call _handle_interrupt

    ld x1, _running_process
    ld x3, 31 * 8 (x1)
    csrw sepc, x3

    .irp index, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
    ld x\index, (\index - 1) * 8(x1)
    .endr

    ld x1, 0(x1)
    sret
