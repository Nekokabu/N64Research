/* task_timing v52: run a function on another stack (the game's image is restored over libdragon's own, at the top of RDRAM) */
    .set noreorder
    .text
    .globl call_on_stack
    .ent call_on_stack
call_on_stack:
    move    $t0, $sp
    move    $sp, $a1
    daddiu  $sp, $sp, -32
    sd      $ra, 16($sp)
    sd      $t0, 24($sp)
    jalr    $a0
    nop
    ld      $ra, 16($sp)
    ld      $t0, 24($sp)
    move    $sp, $t0
    jr      $ra
    nop
    .end call_on_stack
