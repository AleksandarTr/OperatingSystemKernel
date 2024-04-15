.global _allocateChunk
.global mem_alloc_
.global mem_free

_allocateChunk:
    li a0, 4
    ecall
    ret

mem_alloc_:
    mv a1, a0
    li a0, 1
    ecall
    ret

mem_free:
    mv a1, a0
    li a0, 2
    ecall
    ret