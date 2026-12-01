###################################################################
# rsp_replay.S (task_timing v22; v24: DP_END and read-then-write entries): replay the SP DMA transfers of a
# recorded graphics task, without the task.
#
# The table is a list of 8-byte entries, 384 of them (3 KiB) in DMEM 0x000-0xBFF at a time:
#   word 0: bit 31 = the transfer writes RDRAM, bit 30 = no transfer (only the delay),
#           bit 29 = (writes) once the transfer has ended, write DP_END (the value in DMEM 0xFF4: the END the RDP
#                    already has, so nothing is added to its list),
#           bit 28 = first read the same bytes from RDRAM, then do the transfer (a write then puts back what was there),
#           bits 23..0 = RDRAM address; a zero word ends the replay
#   word 1: bits 31..16 = length - 1, bits 15..0 = iterations of a 3-cycle delay loop run after the previous
#           transfer has ended and before this one is started
# The CPU puts the first 3 KiB into DMEM and the RDRAM address of the rest into DMEM 0xFF8; the microcode fetches
# each further 3 KiB with a DMA of its own. The transfers use DMEM 0xC00 onward (at most 1008 bytes).
###################################################################
#include <rsp.inc>

    .data
    .align 3
REPLAY_PAD: .long 0, 0

    .text
    .globl _start
_start:
    lw s1, 0xFF8(zero)
    lw s3, 0xFF4(zero)
    li s2, 0xC00
    li s4, 0
    li s0, 0
next:
    bne s0, s2, entry
    nop
refill:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, refill
    nop
    mtc0 zero, COP0_DMA_SPADDR
    mtc0 s1, COP0_DMA_RAMADDR
    li t0, 0xBFF
    mtc0 t0, COP0_DMA_READ
    addiu s1, s1, 0xC00
    li s0, 0
refill_wait:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, refill_wait
    nop
entry:
    mfc0 t0, COP0_SP_STATUS      # v78: signal 7 set by the CPU = stop here
    andi t0, t0, 0x4000
    bnez t0, done
    nop
    lw t1, 0(s0)
    lw t2, 4(s0)
    beqz t1, done
    addiu s0, s0, 8
busy:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, busy
    nop
    andi t3, t2, 0xFFFF
delay:
    bnez t3, delay
    addiu t3, t3, -1
    sll t0, t1, 1
    bltz t0, next
    srl t2, t2, 16
    sll t0, t1, 3
    bgez t0, transfer
    nop
    mtc0 s2, COP0_DMA_SPADDR
    mtc0 t1, COP0_DMA_RAMADDR
    mtc0 t2, COP0_DMA_READ
pair_wait:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, pair_wait
    nop
transfer:
    addiu s4, s4, 1              # v91: transfers started, kept in DMEM 0xFFC for the CPU
    sw s4, 0xFFC(zero)
    mtc0 s2, COP0_DMA_SPADDR
    mtc0 t1, COP0_DMA_RAMADDR
    bltz t1, write
    nop
    b next
    mtc0 t2, COP0_DMA_READ
write:
    mtc0 t2, COP0_DMA_WRITE
    sll t0, t1, 2
    bgez t0, next
    nop
end_wait:
    mfc0 t0, COP0_DMA_BUSY
    bnez t0, end_wait
    nop
    b next
    mtc0 s3, COP0_DP_END
done:
    break
    nop
