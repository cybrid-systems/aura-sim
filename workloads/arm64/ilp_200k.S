.global _start
.text
_start:
    movz x0, #200000 & 0xffff
    movk x0, #200000 >> 16, lsl #16
    movz x1, #0
    movz x2, #0
    movz x3, #0
    movz x4, #0
1:
    add x2, x2, #1
    add x3, x3, #1
    add x4, x4, #1
    add x1, x1, x0
    subs x0, x0, #1
    b.ne 1b
    movz x0, #0
    movz x8, #94
    svc #0
