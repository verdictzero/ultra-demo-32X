| ULTRA DEMO 32X - Sega CD sub 68000.  Loaded at address 0 of Program RAM by the
| cartridge, so these are the real exception vectors; no CD BIOS is involved.
        .section .vectors,"ax"
        .long   0x0001FF00, start
        .long   err, err, err, err, err, err, err, err, err, err
        .rept   12
        .long   err
        .endr
        .long   err
        .long   irq_gfx                 | 1 ASIC finished
        .long   irq_vbl                 | 2 main CPU's vertical blank
        .long   irq_nop                 | 3 timer
        .long   irq_nop                 | 4 CD drive
        .long   irq_nop                 | 5 CD data
        .long   irq_nop                 | 6 subcode
        .long   irq_nop
        .rept   32
        .long   err
        .endr
        .text
start:  move.w  #0x2700,%sr
        lea     __bss_start,%a0
        lea     __bss_end,%a1
1:      clr.w   (%a0)+
        cmpa.l  %a1,%a0
        blo.s   1b
        jmp     main
err:    bra.s   err
irq_nop: rte
irq_gfx:                                | start the next queued operation
        movem.l %d0-%d1/%a0-%a1,-(%sp)
        jsr     asic_next
        movem.l (%sp)+,%d0-%d1/%a0-%a1
        rte
irq_vbl:
        addq.w  #1,ticks
        rte

| void cloud_row(u8 *dst, const u8 *a, const u8 *b, const u8 *la, const u8 *lb, const u8 *lut, u16 n)
|   n bytes (2n texels): nibble = lut[la[a] + lb[b]], packed two per byte
        .globl  cloud_row
cloud_row:
        movem.l %d2-%d6/%a2-%a5,-(%sp)
        movem.l 40(%sp),%a0-%a5
        move.l  64(%sp),%d6
        subq.w  #1,%d6
        moveq   #0,%d0
        moveq   #0,%d1
        moveq   #0,%d2
1:      move.b  (%a1)+,%d0
        move.b  (%a3,%d0.w),%d1
        move.b  (%a2)+,%d0
        move.b  (%a4,%d0.w),%d2
        add.w   %d2,%d1
        move.b  (%a5,%d1.w),%d3
        lsl.b   #4,%d3
        moveq   #0,%d1
        move.b  (%a1)+,%d0
        move.b  (%a3,%d0.w),%d1
        move.b  (%a2)+,%d0
        move.b  (%a4,%d0.w),%d2
        add.w   %d2,%d1
        or.b    (%a5,%d1.w),%d3
        moveq   #0,%d1
        move.b  %d3,(%a0)+
        dbra    %d6,1b
        movem.l (%sp)+,%d2-%d6/%a2-%a5
        rts

| void trace_rows(s16 *out, const s16 *k_end, const s16 *p, u32 n, u32 mip)
|   one ASIC trace vector per row; k is read backwards.  p: qx qy vx vy ox oy
        .globl  trace_rows
trace_rows:
        movem.l %d2-%d7/%a2-%a4,-(%sp)
        movem.l 40(%sp),%a0-%a2
        move.l  52(%sp),%d7
        move.l  56(%sp),%d6
        movem.w (%a2),%d2-%d5
        move.w  8(%a2),%a3
        move.w  10(%a2),%a4
        subq.w  #1,%d7
1:      move.w  -(%a1),%d0
        .irp    r, d2, d3, d4, d5
        move.w  %d0,%d1
        muls.w  %\r,%d1                 | 2.14 x 5.11
        add.l   %d1,%d1
        add.l   %d1,%d1
        swap    %d1
        .ifc    \r,d2
        add.w   %a3,%d1
        .endif
        .ifc    \r,d3
        add.w   %a4,%d1
        .endif
        asr.w   %d6,%d1
        move.w  %d1,(%a0)+
        .endr
        dbra    %d7,1b
        movem.l (%sp)+,%d2-%d7/%a2-%a4
        rts
