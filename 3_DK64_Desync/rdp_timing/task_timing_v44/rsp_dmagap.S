###################################################################
# rsp_dmagap.S (task_timing v40): what an SP DMA transfer costs the RSP, by the time since the transfer before it.
#
# A table of 8-byte entries in DMEM 0x000-0xBFF (at most 383; a zero word ends it):
#   word 0: bit 31 = the transfer writes RDRAM (DMEM -> RDRAM), bit 30 = no transfer (the same path without the
#           write of the length register), bit 29 = "queued": wait for DMA_FULL to clear instead of DMA_BUSY (the
#           transfer is handed over while the one before it still runs and starts the moment that one ends),
#           bits 27..24 = empty instructions (0 to 15) between the end of the wait and the start,
#           bits 23..0 = RDRAM address
#   word 1: bits 31..16 = length - 1, bits 15..0 = iterations of a delay loop after the wait
# v44: DMEM 0xFF0 = what the delay loop does in every iteration besides counting (work0 to work15 below),
# DMEM 0xFF4 = the DMEM address it uses.
# v42: word 0 bit 28 = write DP_END just before the start (write and skip entries): the value starts at DMEM 0xFE8
# and grows by DMEM 0xFEC with every entry (0: the same value every time).
# The transfers use DMEM 0xC00 onward (at most 1000 bytes). Everything an entry needs is computed before the wait:
# after the wait come  jr / mtc0 SP address / the empty instructions / mtc0 RDRAM address / j / mtc0 length.
###################################################################
#include <rsp.inc>

    .data
    .align 3
GAP_PAD: .long 0, 0

    .text
    .globl _start
_start:
    li s0, 0
    li s4, 0xC00
    la s5, rd_end
    la s6, wr_end
    la s7, sk_end
    la a0, dwr_end
    la a1, dsk_end
    lw a2, 0xFE8(zero)
    lw a3, 0xFEC(zero)
    la s3, work0
    lw t0, 0xFF0(zero)
    lw s1, 0xFF4(zero)
    sll t0, t0, 6
    add s3, s3, t0
next:
    lw t1, 0(s0)
    lw t2, 4(s0)
    beqz t1, done
    addiu s0, s0, 8
    andi t3, t2, 0xFFFF
    srl t4, t2, 16
    srl t6, t1, 22
    andi t6, t6, 0x3C
    sll t7, t1, 1
    bltz t7, 1f
    ori t8, s7, 0
    bltz t1, 1f
    ori t8, s6, 0
    ori t8, s5, 0
1:  sll t9, t1, 3
    bgez t9, 3f
    nop
    bltz t7, 3f
    ori t8, a1, 0
    ori t8, a0, 0
3:  sub t8, t8, t6
    ori t6, t8, 0
    beqz t3, 2f
    sll t5, t1, 2
    ori t6, s3, 0
2:  bltz t5, wait_full
    nop
wait_busy:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, wait_busy
    nop
    jr t6
    mtc0 s4, COP0_DMA_SPADDR
wait_full:
    mfc0 t0, COP0_DMA_FULL
    bnez t0, wait_full
    nop
    jr t6
    mtc0 s4, COP0_DMA_SPADDR
    .balign 64
work0:                                  # none
    bnez t3, work0
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work1:                                  # alu4
    addiu t0, t0, 1
    addiu t0, t0, 1
    addiu t0, t0, 1
    addiu t0, t0, 1
    bnez t3, work1
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work2:                                  # vec4
    vaddc $v02, $v03, $v04
    vaddc $v02, $v03, $v04
    vaddc $v02, $v03, $v04
    vaddc $v02, $v03, $v04
    bnez t3, work2
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work3:                                  # pair4
    vaddc $v02, $v03, $v04
    addiu t0, t0, 1
    vaddc $v02, $v03, $v04
    addiu t0, t0, 1
    vaddc $v02, $v03, $v04
    addiu t0, t0, 1
    vaddc $v02, $v03, $v04
    addiu t0, t0, 1
    bnez t3, work3
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work4:                                  # lw4
    lw t0, 0(s1)
    lw v0, 4(s1)
    lw v1, 8(s1)
    lw t9, 12(s1)
    bnez t3, work4
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work5:                                  # lw_vec4
    lw t0, 0(s1)
    vaddc $v02, $v03, $v04
    lw t0, 0(s1)
    vaddc $v02, $v03, $v04
    lw t0, 0(s1)
    vaddc $v02, $v03, $v04
    lw t0, 0(s1)
    vaddc $v02, $v03, $v04
    bnez t3, work5
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work6:                                  # lqv4
    lqv $v05, 0, 0, s1
    lqv $v06, 0, 16, s1
    lqv $v07, 0, 32, s1
    lqv $v08, 0, 48, s1
    bnez t3, work6
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work7:                                  # lqv_alu4
    lqv $v05, 0, 0, s1
    addiu t0, t0, 1
    lqv $v05, 0, 0, s1
    addiu t0, t0, 1
    lqv $v05, 0, 0, s1
    addiu t0, t0, 1
    lqv $v05, 0, 0, s1
    addiu t0, t0, 1
    bnez t3, work7
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work8:                                  # mfc2_4
    mfc2 t0, $v02, 0
    mfc2 v0, $v03, 0
    mfc2 v1, $v04, 0
    mfc2 t9, $v02, 2
    bnez t3, work8
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work9:                                  # call
    jal sub
    nop
    bnez t3, work9
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work10:                                  # lh4
    lh t0, 0(s1)
    lhu v0, 2(s1)
    lb v1, 4(s1)
    lbu t9, 5(s1)
    bnez t3, work10
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work11:                                  # vmul4
    vmudh $v02, $v03, $v04
    vmudh $v02, $v03, $v04
    vmudh $v02, $v03, $v04
    vmudh $v02, $v03, $v04
    bnez t3, work11
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work12:                                  # sw4
    sw t0, 0(s1)
    sw v0, 4(s1)
    sw v1, 8(s1)
    sw t9, 12(s1)
    bnez t3, work12
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work13:                                  # mix8
    lw t0, 0(s1)
    vaddc $v02, $v03, $v04
    lh v0, 4(s1)
    vmudh $v09, $v03, $v04
    lqv $v05, 0, 16, s1
    addiu v1, v1, 1
    vand $v10, $v03, $v04
    lhu t9, 6(s1)
    bnez t3, work13
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work14:                                  # vec_sw4
    vaddc $v02, $v03, $v04
    sw t0, 0(s1)
    vaddc $v02, $v03, $v04
    sw t0, 0(s1)
    vaddc $v02, $v03, $v04
    sw t0, 0(s1)
    vaddc $v02, $v03, $v04
    sw t0, 0(s1)
    bnez t3, work14
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
work15:                                  # lw_alu4
    lw t0, 0(s1)
    addiu v0, v0, 1
    lw t0, 0(s1)
    addiu v0, v0, 1
    lw t0, 0(s1)
    addiu v0, v0, 1
    lw t0, 0(s1)
    addiu v0, v0, 1
    bnez t3, work15
    addiu t3, t3, -1
    jr t8
    nop
    .balign 64
sub:
    jr ra
    nop
    .rept 15
    nop
    .endr
rd_end:
    mtc0 t1, COP0_DMA_RAMADDR
    j next
    mtc0 t4, COP0_DMA_READ
    .rept 15
    nop
    .endr
wr_end:
    mtc0 t1, COP0_DMA_RAMADDR
    j next
    mtc0 t4, COP0_DMA_WRITE
    .rept 15
    nop
    .endr
sk_end:
    nop
    j next
    nop
    .rept 15
    nop
    .endr
dwr_end:
    mtc0 a2, COP0_DP_END
    addu a2, a2, a3
    mtc0 t1, COP0_DMA_RAMADDR
    j next
    mtc0 t4, COP0_DMA_WRITE
    .rept 15
    nop
    .endr
dsk_end:
    mtc0 a2, COP0_DP_END
    addu a2, a2, a3
    nop
    j next
    nop
done:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, done
    nop
    mfc0 t0, COP0_DMA_FULL
    bnez t0, done
    nop
    break
spin:
    j spin
    nop
