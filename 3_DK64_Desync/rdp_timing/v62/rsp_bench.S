###################################################################
# rsp_bench.S (rdp_timing v52): RSP instruction timing. DMEM 0x000: test number, iteration count.
# Every test is a loop "body; addiu t8,-1; bnez t8; nop" run PARAM_COUNT times, then BREAK.
# The CPU times the run for two counts; the difference is free of the start-up cost.
###################################################################
#include <rsp.inc>

    .data
    .align 4
PARAM_TEST:   .long 0
PARAM_COUNT:  .long 0
PARAM_PAD:    .long 0, 0
VDATA:
    .half 0x0101, 0x0202, 0x0303, 0x0404, 0x0505, 0x0606, 0x0707, 0x0808
    .half 0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666, 0x7777, 0x0888
    .half 0x0010, 0x0020, 0x0030, 0x0040, 0x0050, 0x0060, 0x0070, 0x0080
    .half 0x4000, 0x4000, 0x4000, 0x4000, 0x4000, 0x4000, 0x4000, 0x4000
SCRATCH:
    .fill 256, 1, 0

    .text
    .globl _start

.macro DISPATCH n
    beqz t9, test\n
    addiu t9, t9, -1
.endm
.macro TEST_END n
    addiu t8, t8, -1
    bnez t8, test\n
    nop
    j finish
    nop
.endm

_start:
    lw t9, %lo(PARAM_TEST)(zero)
    lw t8, %lo(PARAM_COUNT)(zero)
    li s0, %lo(VDATA)
    li s1, %lo(SCRATCH)
    lqv $v01, 0,s0
    lqv $v02, 16,s0
    lqv $v03, 32,s0
    lqv $v08, 48,s0
    li t1, 3
    li t2, 5
    li t3, 7
    DISPATCH 0
    DISPATCH 1
    DISPATCH 2
    DISPATCH 3
    DISPATCH 4
    DISPATCH 5
    DISPATCH 6
    DISPATCH 7
    DISPATCH 8
    DISPATCH 9
    DISPATCH 10
    DISPATCH 11
    DISPATCH 12
    DISPATCH 13
    DISPATCH 14
    DISPATCH 15
    DISPATCH 16
    DISPATCH 17
    DISPATCH 18
    DISPATCH 19
    DISPATCH 20
    DISPATCH 21
    DISPATCH 22
    DISPATCH 23
    DISPATCH 24
    DISPATCH 25
    DISPATCH 26
    DISPATCH 27
    DISPATCH 28
    DISPATCH 29
finish:
    break
    nop
    j finish
    nop

# 0: the empty loop
test0:
    TEST_END 0
# 1: 8 independent scalar ALU instructions
test1:
    addu t4, t1, t2
    subu t5, t2, t3
    and  t6, t1, t3
    or   t7, t2, t1
    xor  a0, t1, t2
    addiu a1, t3, 9
    sll  a2, t1, 3
    slt  a3, t1, t2
    TEST_END 1
# 2: 8 dependent scalar ALU instructions
test2:
    addiu t4, t4, 1
    addiu t4, t4, 1
    addiu t4, t4, 1
    addiu t4, t4, 1
    addiu t4, t4, 1
    addiu t4, t4, 1
    addiu t4, t4, 1
    addiu t4, t4, 1
    TEST_END 2
# 3: 4 loads, results unused
test3:
    lw t4, 0(s0)
    lw t5, 4(s0)
    lw t6, 8(s0)
    lw t7, 12(s0)
    TEST_END 3
# 4: 4 x (load, use in the next instruction)
test4:
    lw t4, 0(s0)
    addu a0, t4, t4
    lw t5, 4(s0)
    addu a1, t5, t5
    lw t6, 8(s0)
    addu a2, t6, t6
    lw t7, 12(s0)
    addu a3, t7, t7
    TEST_END 4
# 5: 4 x (load, unrelated instruction, use)
test5:
    lw t4, 0(s0)
    addu v0, t1, t2
    addu a0, t4, t4
    lw t5, 4(s0)
    addu v0, t1, t2
    addu a1, t5, t5
    lw t6, 8(s0)
    addu v0, t1, t2
    addu a2, t6, t6
    lw t7, 12(s0)
    addu v0, t1, t2
    addu a3, t7, t7
    TEST_END 5
# 6: 4 stores
test6:
    sw t1, 0(s1)
    sw t2, 4(s1)
    sw t3, 8(s1)
    sw t1, 12(s1)
    TEST_END 6
# 7: 4 x (store, load of the same word)
test7:
    sw t1, 0(s1)
    lw t4, 0(s1)
    sw t2, 4(s1)
    lw t5, 4(s1)
    sw t3, 8(s1)
    lw t6, 8(s1)
    sw t1, 12(s1)
    lw t7, 12(s1)
    TEST_END 7
# 8: 4 taken branches (each with its delay slot)
test8:
    b 81f
    nop
81: b 82f
    nop
82: b 83f
    nop
83: b 84f
    nop
84:
    TEST_END 8
# 9: 4 branches not taken
test9:
    bne zero, zero, finish
    nop
    bne zero, zero, finish
    nop
    bne zero, zero, finish
    nop
    bne zero, zero, finish
    nop
    TEST_END 9
# 10: 2 x jal / jr
test10:
    jal sub10
    nop
    jal sub10
    nop
    TEST_END 10
sub10:
    jr ra
    nop
# 11: 8 independent vector operations
test11:
    vadd  $v04, $v01, $v02
    vsub  $v05, $v01, $v02
    vand  $v06, $v01, $v03
    vor   $v07, $v02, $v03
    vxor  $v09, $v01, $v02
    vaddc $v10, $v01, $v03
    vsubc $v11, $v02, $v03
    vnand $v12, $v01, $v02
    TEST_END 11
# 12: 8 dependent vector operations
test12:
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    vadd $v04, $v04, $v01
    TEST_END 12
# 13: 8 multiply-accumulates
test13:
    vmudn $v04, $v01, $v02
    vmadh $v04, $v02, $v03
    vmadn $v05, $v01, $v03
    vmadh $v04, $v01, $v08
    vmudl $v06, $v01, $v02
    vmadm $v06, $v02, $v03
    vmadn $v07, $v03, $v08
    vmadh $v06, $v01, $v02
    TEST_END 13
# 14: 4 vector loads
test14:
    lqv $v04, 0,s0
    lqv $v05, 16,s0
    lqv $v06, 32,s0
    lqv $v07, 48,s0
    TEST_END 14
# 15: 4 vector stores
test15:
    sqv $v01, 0,s1
    sqv $v02, 16,s1
    sqv $v03, 32,s1
    sqv $v08, 48,s1
    TEST_END 15
# 16: 4 x (vector load, use in the next instruction)
test16:
    lqv $v04, 0,s0
    vadd $v09, $v04, $v01
    lqv $v05, 16,s0
    vadd $v10, $v05, $v01
    lqv $v06, 32,s0
    vadd $v11, $v06, $v01
    lqv $v07, 48,s0
    vadd $v12, $v07, $v01
    TEST_END 16
# 17: 4 mfc2
test17:
    mfc2 t4, $v01.e0
    mfc2 t5, $v02.e1
    mfc2 t6, $v03.e2
    mfc2 t7, $v08.e3
    TEST_END 17
# 18: 4 mtc2
test18:
    mtc2 t1, $v04.e0
    mtc2 t2, $v05.e1
    mtc2 t3, $v06.e2
    mtc2 t1, $v07.e3
    TEST_END 18
# 19: 4 x (mtc2, vector use in the next instruction)
test19:
    mtc2 t1, $v04.e0
    vadd $v09, $v04, $v01
    mtc2 t2, $v05.e0
    vadd $v10, $v05, $v01
    mtc2 t3, $v06.e0
    vadd $v11, $v06, $v01
    mtc2 t1, $v07.e0
    vadd $v12, $v07, $v01
    TEST_END 19
# 20: 4 x (mfc2, scalar use in the next instruction)
test20:
    mfc2 t4, $v01.e0
    addu a0, t4, t4
    mfc2 t5, $v02.e0
    addu a1, t5, t5
    mfc2 t6, $v03.e0
    addu a2, t6, t6
    mfc2 t7, $v08.e0
    addu a3, t7, t7
    TEST_END 20
# 21: 4 x (vector compare, cfc2)
test21:
    vlt $v04, $v01, $v02
    cfc2 t4, COP2_CTRL_VCC
    vge $v05, $v01, $v02
    cfc2 t5, COP2_CTRL_VCC
    veq $v06, $v01, $v03
    cfc2 t6, COP2_CTRL_VCC
    vne $v07, $v02, $v03
    cfc2 t7, COP2_CTRL_VCC
    TEST_END 21
# 22: 4 x (scalar, vector), independent
test22:
    addu t4, t1, t2
    vadd $v04, $v01, $v02
    subu t5, t2, t3
    vsub $v05, $v01, $v02
    and  t6, t1, t3
    vand $v06, $v01, $v03
    or   t7, t2, t1
    vor  $v07, $v02, $v03
    TEST_END 22
# 23: 4 x (vector, scalar), independent
test23:
    vadd $v04, $v01, $v02
    addu t4, t1, t2
    vsub $v05, $v01, $v02
    subu t5, t2, t3
    vand $v06, $v01, $v03
    and  t6, t1, t3
    vor  $v07, $v02, $v03
    or   t7, t2, t1
    TEST_END 23
# 24: 4 mfc0 of DP_STATUS
test24:
    mfc0 t4, COP0_DP_STATUS
    mfc0 t5, COP0_DP_STATUS
    mfc0 t6, COP0_DP_STATUS
    mfc0 t7, COP0_DP_STATUS
    TEST_END 24
# 25: 4 mfc0 of SP_STATUS
test25:
    mfc0 t4, COP0_SP_STATUS
    mfc0 t5, COP0_SP_STATUS
    mfc0 t6, COP0_SP_STATUS
    mfc0 t7, COP0_SP_STATUS
    TEST_END 25
# 26: reciprocal: 2 x (vrcph, vrcpl, vrcph)
test26:
    vrcph $v04.e0, $v01.e0
    vrcpl $v05.e0, $v02.e0
    vrcph $v04.e0, $v03.e0
    vrcph $v06.e1, $v01.e1
    vrcpl $v07.e1, $v02.e1
    vrcph $v06.e1, $v03.e1
    TEST_END 26
# 27: 8 vector operations with an element broadcast
test27:
    vadd  $v04, $v01, $v02.e0
    vsub  $v05, $v01, $v02.e1
    vmudh $v06, $v01, $v03.e2
    vmadh $v06, $v02, $v03.e3
    vadd  $v07, $v02, $v03.e4
    vmudn $v09, $v01, $v08.e5
    vmadn $v09, $v02, $v08.e6
    vxor  $v10, $v01, $v02.e7
    TEST_END 27
# 28: packed and partial vector loads / stores
test28:
    ldv $v04.e0, 0,s0
    luv $v05, 8,s0
    lsv $v06.e0, 16,s0
    llv $v07.e0, 24,s0
    sdv $v01.e0, 0,s1
    suv $v02, 8,s1
    ssv $v03.e0, 16,s1
    slv $v08.e0, 24,s1
    TEST_END 28
# 29: a vertex transform as the graphics microcodes do it: load, 6 multiply-accumulates, add, store, mfc2, sh
test29:
    ldv $v04.e0, 0,s0
    vmudn $v09, $v01, $v04.e0
    vmadh $v09, $v02, $v04.e0
    vmadn $v09, $v01, $v04.e1
    vmadh $v10, $v02, $v04.e1
    vmadn $v09, $v03, $v04.e2
    vmadh $v10, $v08, $v04.e2
    vadd  $v10, $v10, $v03
    sdv $v10.e0, 0,s1
    mfc2 t4, $v10.e0
    sh t4, 16(s1)
    addiu s2, s2, 16
    TEST_END 29
