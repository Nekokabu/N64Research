###################################################################
# rsp_spin.S (task_timing v23): the RSP busy for a given time without touching RDRAM.
# DMEM 0x000: iterations; DMEM 0x004: 0 = an empty loop (3 cycles per iteration), 1 = the loop reads DP_STATUS
# (mfc0) every iteration, 2 = it reads SP DMA_BUSY every iteration.
###################################################################
#include <rsp.inc>

    .data
    .align 3
SPIN_PAD: .long 0, 0

    .text
    .globl _start
_start:
    lw t1, 0(zero)
    lw t2, 4(zero)
    beqz t2, spin
    nop
    addiu t3, t2, -1
    beqz t3, dpc
    nop
spreg:
    mfc0 t0, COP0_DMA_BUSY
    bnez t1, spreg
    addiu t1, t1, -1
    break
    nop
dpc:
    mfc0 t0, COP0_DP_STATUS
    bnez t1, dpc
    addiu t1, t1, -1
    break
    nop
spin:
    bnez t1, spin
    addiu t1, t1, -1
    break
    nop
