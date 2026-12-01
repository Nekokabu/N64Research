###################################################################
# rsp_dmaloop.S (task_timing v34): the RSP reading RDRAM by DMA at a steady pace, for good (the CPU halts it).
# DMEM 0x000: offset of the first read; 0x004: step; 0x008: mask of the region; 0x00C: base of the region;
# 0x010: iterations of the pause after starting a transfer (3 cycles each). Each transfer: 64 bytes to DMEM 0x800.
###################################################################
#include <rsp.inc>

    .data
    .align 3
DMALOOP_PAD: .long 0, 0

    .text
    .globl _start
_start:
    lw t1, 0(zero)
    lw t2, 4(zero)
    lw t3, 8(zero)
    lw t4, 12(zero)
    lw t5, 16(zero)
    li t6, 0x800
loop:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, loop
    nop
    mtc0 t6, COP0_DMA_SPADDR
    and t7, t1, t3
    addu t7, t7, t4
    mtc0 t7, COP0_DMA_RAMADDR
    li t0, 63
    mtc0 t0, COP0_DMA_READ
    addu t1, t1, t2
    addu t0, t5, zero
pause:
    bnez t0, pause
    addiu t0, t0, -1
    j loop
    nop
