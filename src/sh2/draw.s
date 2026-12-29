! ULTRA DEMO 32X - terrain and billboard inner loops
!
! Terrain is a front-to-back height field.  The view is cut into depth slices;
! a slice walks one straight line across the map, so x and y need two adds per
! column and no multiply.  ybuf[] holds, per 2-pixel column, the highest row
! drawn so far as 16.16.
        .text

! void slice_raw(const SliceArgs *a)
!   One map sample per column, flat-coloured runs.  Used past the lerp range.
!   a: 0 x17, 4 y24, 8 dx, 12 dy, 16 map, 20 K, 24 S, 28 lut, 32 ybuf, 36 ybuf_end, 40 fbcol
!   x17/y24 place the integer cell number where a single 16-bit shift turns
!   (y & 0x7F000000) | (x & 0x00FE0000) into a byte offset in a 128x128 map.
        .align  4
        .global _slice_raw
_slice_raw:
        mov.l   r8,@-r15
        mov.l   r9,@-r15
        mov.l   r10,@-r15
        mov.l   r11,@-r15
        mov.l   r12,@-r15
        mov.l   r13,@-r15
        mov.l   r14,@-r15
        mov.l   @(40,r4),r0
        mov.l   r0,@-r15                ! 0(sp) = fb column base
        mov.l   @(20,r4),r2             ! K
        mov.l   @(24,r4),r3             ! S
        mov.l   @(8,r4),r6
        mov.l   @(12,r4),r7
        mov.l   @(16,r4),r8
        mov.l   @(28,r4),r13
        mov.l   @(32,r4),r11
        mov.l   @(36,r4),r12
        mov.l   @(4,r4),r5
        mov.l   @(0,r4),r4
        mov.l   raw_my,r9
        mov.l   raw_mx,r10
        .align  2
raw_loop:
        mov     r5,r0
        and     r9,r0
        mov     r4,r1
        and     r10,r1
        or      r1,r0
        shlr16  r0
        mov.w   @(r0,r8),r1             ! height:10 material:6
        add     r6,r4
        mulu.w  r1,r3
        mov.l   @r11,r0                 ! current top (16.16 rows)
        add     r7,r5
        sts     macl,r14
        add     r0,r14
        cmp/gt  r2,r14                  ! H*S + top > K  <=>  new row above top
        bt      raw_vis
raw_next:
        add     #4,r11
        cmp/eq  r11,r12
        bf      raw_loop
raw_done:
        add     #4,r15
        mov.l   @r15+,r14
        mov.l   @r15+,r13
        mov.l   @r15+,r12
        mov.l   @r15+,r11
        mov.l   @r15+,r10
        mov.l   @r15+,r9
        rts
        mov.l   @r15+,r8

        .align  2
raw_vis:
        sts     macl,r14
        neg     r14,r14
        add     r2,r14                  ! new top = K - H*S
        cmp/pz  r14
        bt      1f
        mov     #0,r14
1:      mov.l   r14,@r11
        shlr16  r14
        shlr16  r0
        sub     r0,r14                  ! -(rows)
        neg     r14,r14
        cmp/pl  r14
        bf      raw_next
        mov.l   r3,@-r15                ! need two more registers
        mov.w   raw_320,r3
        mulu.w  r0,r3                   ! bottom row * 320
        mov     r1,r0
        and     #63,r0
        add     r0,r0
        mov.w   @(r0,r13),r1            ! two hazed pixels
        mov     r11,r0
        shlr    r0
        sts     macl,r9
        add     r9,r0
        mov.l   @(4,r15),r9
        add     r9,r0                   ! one row below the run
        ! unrolled by two; every other row swaps the pair, so steps dither
        swap.b  r1,r9
        shlr    r14
        bf      2f
        sub     r3,r0
        mov.w   r9,@r0
2:      tst     r14,r14
        bt      4f
3:      sub     r3,r0
        mov.w   r1,@r0
        sub     r3,r0
        dt      r14
        bf/s    3b
        mov.w   r9,@r0
4:      mov.l   raw_my,r9
        bra     raw_next
        mov.l   @r15+,r3
raw_320: .word  320
        .align  2
raw_my: .long   0x7F000000
raw_mx: .long   0x00FE0000

! void slice_lerp(const LerpArgs *a)
!   Near slices: the projected row is interpolated across 8-column segments from
!   bilinear heights, and every pixel pair gets the 64x64 detail texture.
!   a: 0 x17, 4 y24, 8 dx, 12 dy, 16 map, 20 detail D, 24 dD, 28 lut, 32 ybuf, 36 ybuf_end,
!      40 fbcol, 44 rows (s32 y at every 8th column), 48 detail map
        .align  4
        .global _slice_lerp
_slice_lerp:
        mov.l   r8,@-r15
        mov.l   r9,@-r15
        mov.l   r10,@-r15
        mov.l   r11,@-r15
        mov.l   r12,@-r15
        mov.l   r13,@-r15
        mov.l   r14,@-r15
        sts.l   pr,@-r15
        add     #-24,r15
        mov.l   @(24,r4),r0
        mov.l   r0,@(0,r15)             ! dD
        mov.l   @(40,r4),r0
        mov.l   r0,@(4,r15)             ! fbcol
        mov.l   @(48,r4),r0
        mov.l   r0,@(8,r15)             ! detail
        mov.l   @(36,r4),r0
        mov.l   r0,@(12,r15)            ! end
        mov.l   @(44,r4),r0
        mov.l   r0,@(16,r15)            ! row control points
        mov.w   lerp_320,r2
        mov.l   @(20,r4),r3
        mov.l   @(8,r4),r6
        mov.l   @(12,r4),r7
        mov.l   @(16,r4),r8
        mov.l   @(28,r4),r13
        mov.l   @(32,r4),r11
        mov.l   @(4,r4),r5
        mov.l   @(0,r4),r4
lerp_seg:
        mov.l   @(16,r15),r0
        mov.l   @r0+,r9                 ! y at the left of the segment
        mov.l   @r0,r10
        mov.l   r0,@(16,r15)
        sub     r9,r10
        shar    r10
        shar    r10
        shar    r10                     ! dy per column
        mov     r11,r12
        add     #32,r12
        mov.l   r12,@(20,r15)
        .align  2
lerp_loop:
        mov.l   @r11,r0
        cmp/gt  r9,r0
        bt      lerp_vis
lerp_next:
        mov.l   @(0,r15),r0
        add     r6,r4
        add     r7,r5
        add     r0,r3
        add     #4,r11
        cmp/eq  r11,r12
        bf/s    lerp_loop
        add     r10,r9
        mov.l   @(12,r15),r0
        cmp/eq  r0,r11
        bf      lerp_seg
        add     #24,r15
        lds.l   @r15+,pr
        mov.l   @r15+,r14
        mov.l   @r15+,r13
        mov.l   @r15+,r12
        mov.l   @r15+,r11
        mov.l   @r15+,r10
        mov.l   @r15+,r9
        rts
        mov.l   @r15+,r8
        .align  2
lerp_vis:                               ! r0 = old top, r9 = new top
        mov     r9,r14
        cmp/pz  r14
        bt      1f
        mov     #0,r14
1:      mov.l   r14,@r11
        shlr16  r14
        shlr16  r0
        mulu.w  r0,r2                   ! bottom row * 320
        sub     r14,r0
        cmp/pl  r0
        bf/s    lerp_next
        mov     r0,r14                  ! rows to draw
        mov     r3,r0                   ! detail texel, D = y:16 | x:16
        shlr8   r0
        and     #0xFC,r0
        mov     r0,r12
        mov.l   lerp_dm,r0
        and     r3,r0
        shlr16  r0
        or      r12,r0
        mov.l   @(8,r15),r12
        mov.l   @(r0,r12),r12           ! hi: which neighbouring cell, lo: ramp step
        mov.l   lerp_my,r1              ! map cell -> hazed colour pair
        mov     r5,r0
        and     r1,r0
        mov.l   lerp_mx,r1
        and     r4,r1
        or      r1,r0
        add     r12,r0                  ! jittered cell: soft edges between materials
        shlr16  r0
        mov.w   lerp_7ffe,r1
        and     r1,r0
        mov.w   @(r0,r8),r0
        and     #63,r0
        add     r0,r0
        mov.w   @(r0,r13),r1
        add     r12,r1                  ! -1/0/+1 ramp step on each pixel
        mov     r11,r0
        shlr    r0
        sts     macl,r12
        add     r12,r0
        mov.l   @(4,r15),r12
        add     r12,r0
2:      sub     r2,r0
        mov.w   r1,@r0
        dt      r14
        bf/s    2b
        swap.b  r1,r1
        bra     lerp_next
        mov.l   @(20,r15),r12           ! segment end
lerp_320: .word 320
lerp_7ffe: .word 0x7FFE
        .align  2
lerp_dm: .long  0x3F000000
lerp_my: .long  0x7F000000
lerp_mx: .long  0x00FE0000

! void sky_cols(const u32 *ybuf, u32 n, u32 fbcol, const u16 *sky)
        .align  4
        .global _sky_cols
_sky_cols:
        mov.l   r8,@-r15
        mov.w   sky_320,r3
1:      mov.l   @r4+,r1
        shlr16  r1
        tst     r1,r1
        bt      3f
        mov     r6,r2
        mov     r7,r8
        .align  2
2:      mov.w   @r8+,r0
        dt      r1
        mov.w   r0,@r2
        bf/s    2b
        add     r3,r2
3:      dt      r5
        bf/s    1b
        add     #2,r6
        rts
        mov.l   @r15+,r8
sky_320: .word  320

! void snap_cols(const u32 *ybuf, u32 n, u8 *out)    n multiple of 4
        .align  4
        .global _snap_cols
_snap_cols:
        mov     #4,r3
1:      mov.w   @r4,r0
        mov.b   r0,@r6
        mov.w   @(4,r4),r0
        mov.b   r0,@(1,r6)
        mov.w   @(8,r4),r0
        mov.b   r0,@(2,r6)
        mov.w   @(12,r4),r0
        mov.b   r0,@(3,r6)
        add     #16,r4
        add     #-4,r5
        tst     r5,r5
        bf/s    1b
        add     r3,r6
        rts
        nop

! void spr_run(u32 dst, const u16 *texcol, u32 v, u32 dv, u32 n, u32 haze)
!   One 2-pixel-wide column of a billboard; zero words are transparent, and a
!   zero byte in the overwrite image leaves the frame buffer alone.
        .align  4
        .global _spr_run
_spr_run:
        mov.l   @(0,r15),r3
        mov.l   @(4,r15),r2
        mov.l   r8,@-r15
        mov.w   spr_320,r8
        .align  2
1:      mov     r6,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r5),r1
        add     r7,r6
        tst     r1,r1
        bt      2f
        add     r2,r1
        mov.w   r1,@r4
2:      dt      r3
        bf/s    1b
        add     r8,r4
        rts
        mov.l   @r15+,r8

! mirrored version
        .align  4
        .global _spr_run_flip
_spr_run_flip:
        mov.l   @(0,r15),r3
        mov.l   @(4,r15),r2
        mov.l   r8,@-r15
        mov.w   spr_320,r8
        .align  2
1:      mov     r6,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r5),r1
        add     r7,r6
        tst     r1,r1
        bt      2f
        swap.b  r1,r1
        add     r2,r1
        mov.w   r1,@r4
2:      dt      r3
        bf/s    1b
        add     r8,r4
        rts
        mov.l   @r15+,r8
spr_320: .word  320
        .align  2

! Un-hazed runs, two rows per turn.  Zero words may be written: the overwrite image
! ignores them, which is cheaper than testing.
        .macro  near name, op
        .align  4
        .global \name
\name:  mov.l   @(0,r15),r3
        mov.w   n320\@,r2
        shlr    r3
        bf      1f
        mov     r6,r0                   ! odd row
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r5),r1
        add     r7,r6
        \op
        mov.w   r1,@r4
        add     r2,r4
1:      tst     r3,r3
        bt      3f
2:      mov     r6,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r5),r1
        add     r7,r6
        \op
        mov.w   r1,@r4
        add     r2,r4
        mov     r6,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r5),r1
        add     r7,r6
        \op
        dt      r3
        mov.w   r1,@r4
        bf/s    2b
        add     r2,r4
3:      rts
        nop
n320\@: .word 320
        .endm
        near    _spr_near, " "
        near    _spr_near_flip, "swap.b r1,r1"
