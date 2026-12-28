/* Exact FNV-1a on a big-endian 68000. For the byte after XOR (x),
   x * 0x01000193 = (x << 24) + 16 * (x + 8 * (3*x)) + 3*x.
   The first byte of a zeroed stack long supplies the high term. Alternate
   the accumulator between d0 and d2 to avoid copying it after every byte. */
.text
.even
.macro fnv_byte x, result
    move.b (%a0)+,%d1
    eor.b %d1,\x
    move.b \x,(%sp)
    move.l \x,%d1
    add.l %d1,%d1
    add.l \x,%d1
    move.l %d1,\result
    lsl.l #3,\result
    add.l \x,\result
    lsl.l #4,\result
    add.l %d1,\result
    add.l (%sp),\result
.endm
.globl asm_fnv1a
asm_fnv1a:
    /* Use caller-saved a1 for the original count. The scratch long
       replaces the old d4 save, keeping the frame at 12 bytes. */
    movem.l %d2-%d3,-(%sp)
    clr.l -(%sp)
    move.l 16(%sp),%d0
    move.l 20(%sp),%a0
    move.l 24(%sp),%d3
    move.l %d3,%a1
    lsr.l #3,%d3
    beq 3f
1:
    .rept 4
    fnv_byte %d0,%d2
    fnv_byte %d2,%d0
    .endr
    subq.l #1,%d3
    bne 1b
3:
    move.l %a1,%d3
    and.l #7,%d3
    beq 5f
4:
    fnv_byte %d0,%d2
    move.l %d2,%d0
    subq.l #1,%d3
    bne 4b
5:
    addq.l #4,%sp
    movem.l (%sp)+,%d2-%d3
    rts
