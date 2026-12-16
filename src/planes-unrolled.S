.text
/* Four pre-shifted Monaco 9 contribution planes; plain 68000, C ABI.
   Each plane has 95 64-byte glyph slots, each with eleven longwords.
   Existing caller clears boundary/tail bytes and guarantees even row base,
   64-byte stride, 4..84 glyphs divisible by four and bounded output. */
.globl asm_ascii_planes_unrolled
/* MOVEM saves eleven longwords: the first C argument is at 48(sp), including
   the return address. Changing the saved register set requires changing every
   argument offset below. Unrolling depends on the documented multiple-of-four
   cell count; this entry point is not a general unaligned byte copier. */
asm_ascii_planes_unrolled:
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    move.l 48(%sp),%a0
    move.l 52(%sp),%a1
    move.l 56(%sp),%a2
    suba.l #2048,%a2
    move.l 60(%sp),%d6
    lsr.l #2,%d6
    move.l #0xff000000,%d7
.Lunrolled_group:
    moveq #0,%d0
    move.b (%a1)+,%d0
    lsl.w #6,%d0
    lea (%a2,%d0.w),%a3
    moveq #0,%d0
    move.b (%a1)+,%d0
    lsl.w #6,%d0
    lea (%a2,%d0.w),%a4
    adda.l #6080,%a4
    moveq #0,%d0
    move.b (%a1)+,%d0
    lsl.w #6,%d0
    lea (%a2,%d0.w),%a5
    adda.l #12160,%a5
    moveq #0,%d0
    move.b (%a1)+,%d0
    lsl.w #6,%d0
    lea (%a2,%d0.w),%a6
    adda.l #18240,%a6
    move.l %a0,%d0
    btst #0,%d0
    bne .Lunrolled_odd
 /* Each group contributes 24 shifted bits. Preserve only the first
    byte of overlap. An odd destination stores the tail byte, aligned
    middle word and leading byte separately, never touching its neighbour. */
.macro combine_row
    move.l (%a3)+,%d0
    or.l (%a4)+,%d0
    or.l (%a5)+,%d0
    or.l (%a6)+,%d0
.endm
    .irp y,0,64,128,192,256,320,384,448,512,576,640
    combine_row
    move.l \y(%a0),%d1
    and.l %d7,%d1
    or.l %d1,%d0
    move.l %d0,\y(%a0)
    .endr
    bra .Lunrolled_next
.Lunrolled_odd:
    .irp y,0,64,128,192,256,320,384,448,512,576,640
    combine_row
    move.b %d0,\y+3(%a0)
    lsr.l #8,%d0
    move.w %d0,\y+1(%a0)
    swap %d0
    or.b %d0,\y(%a0)
    .endr
.Lunrolled_next:
    lea 3(%a0),%a0
    subq.w #1,%d6
    bne .Lunrolled_group
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts
