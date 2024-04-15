.global turnOff
.global isPrivileged

turnOff:
    call isPrivileged
    bne a0, x0, powerOff
    ret
powerOff:
    li x1, 0x5555
    li x2, 0x100000
    sw x1, 0(x2)
    ret

isPrivileged:
    li a0, 0x3
    ecall
    ret