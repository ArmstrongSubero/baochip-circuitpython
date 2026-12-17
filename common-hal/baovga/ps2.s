.option norvc
    addi x7,  x0, 4
    addi x8,  x0, 8
    addi x9,  x0, 1
    slli x9,  x9, 10
frame:
    addi x10, x0, 0
    addi x11, x0, 11
bit:
    lui  x12, 0x10
high:
    and  x5,  x21, x7
    bne  x5,  x0, low_arm
    addi x12, x12, -1
    bne  x12, x0, high
    jal  x0,  frame
low_arm:
    lui  x12, 0x10
low:
    and  x5,  x21, x7
    beq  x5,  x0, edge
    addi x12, x12, -1
    bne  x12, x0, low
    jal  x0,  frame
edge:
    and  x6,  x21, x8
    srli x10, x10, 1
    beq  x6,  x0, zero
    or   x10, x10, x9
zero:
    addi x11, x11, -1
    bne  x11, x0, bit
    addi x19, x10, 0
    jal  x0,  frame
