| Runtime support shared by both 68000 programs
        .text
        .globl  __mulsi3
__mulsi3:
        move.w  4(%sp),%d0
        mulu.w  10(%sp),%d0
        move.w  6(%sp),%d1
        mulu.w  8(%sp),%d1
        add.w   %d1,%d0
        swap    %d0
        clr.w   %d0
        move.w  6(%sp),%d1
        mulu.w  10(%sp),%d1
        add.l   %d1,%d0
        rts
        .globl  __udivsi3, __umodsi3, __divsi3, __modsi3
__udivsi3:
        move.l  %d2,-(%sp)
        move.l  8(%sp),%d0
        move.l  12(%sp),%d1
        bsr.s   udiv
        move.l  (%sp)+,%d2
        rts
__umodsi3:
        move.l  %d2,-(%sp)
        move.l  8(%sp),%d0
        move.l  12(%sp),%d1
        bsr.s   udiv
        move.l  %d1,%d0
        move.l  (%sp)+,%d2
        rts
__divsi3:
        move.l  %d2,-(%sp)
        move.l  8(%sp),%d0
        move.l  12(%sp),%d1
        move.l  %d0,%d2
        eor.l   %d1,%d2
        move.l  %d2,-(%sp)
        tst.l   %d0
        bpl.s   1f
        neg.l   %d0
1:      tst.l   %d1
        bpl.s   2f
        neg.l   %d1
2:      bsr.s   udiv
        tst.l   (%sp)+
        bpl.s   3f
        neg.l   %d0
3:      move.l  (%sp)+,%d2
        rts
__modsi3:
        move.l  %d2,-(%sp)
        move.l  8(%sp),%d0
        move.l  12(%sp),%d1
        move.l  %d0,-(%sp)
        bpl.s   1f
        neg.l   %d0
1:      tst.l   %d1
        bpl.s   2f
        neg.l   %d1
2:      bsr.s   udiv
        move.l  %d1,%d0
        tst.l   (%sp)+
        bpl.s   3f
        neg.l   %d0
3:      move.l  (%sp)+,%d2
        rts
| d0 / d1 -> d0 quotient, d1 remainder; clobbers d2
udiv:   cmp.l   #0x10000,%d1
        bhs.s   2f
        move.l  %d0,%d2                 | 32/16: two hardware divides
        clr.w   %d2
        swap    %d2
        divu.w  %d1,%d2
        move.w  %d2,-(%sp)
        move.w  %d0,%d2
        divu.w  %d1,%d2
        moveq   #0,%d1
        swap    %d2
        move.w  %d2,%d1
        swap    %d2
        moveq   #0,%d0
        move.w  (%sp)+,%d0
        swap    %d0
        move.w  %d2,%d0
        rts
2:      movem.l %d3-%d4,-(%sp)          | rare: shift and subtract
        moveq   #0,%d2
        moveq   #31,%d3
        move.l  %d1,%d4
        moveq   #0,%d1
3:      add.l   %d0,%d0
        addx.l  %d1,%d1
        add.l   %d2,%d2
        cmp.l   %d4,%d1
        blo.s   4f
        sub.l   %d4,%d1
        addq.l  #1,%d2
4:      dbra    %d3,3b
        move.l  %d2,%d0
        movem.l (%sp)+,%d3-%d4
        rts
        .globl  memcpy, memset
memcpy: move.l  4(%sp),%a1
        move.l  8(%sp),%a0
        move.l  12(%sp),%d0
        beq.s   2f
1:      move.b  (%a0)+,(%a1)+
        subq.l  #1,%d0
        bne.s   1b
2:      move.l  4(%sp),%d0
        rts
memset: move.l  4(%sp),%a1
        move.l  8(%sp),%d1
        move.l  12(%sp),%d0
        beq.s   2f
1:      move.b  %d1,(%a1)+
        subq.l  #1,%d0
        bne.s   1b
2:      move.l  4(%sp),%d0
        rts

