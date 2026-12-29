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

! void slice_wide(const LerpArgs *a)
!   slice_lerp for the ground at our feet: one sample per two columns, long writes.
!   Near slices: the projected row is interpolated across 8-column segments from
!   bilinear heights, and every pixel pair gets the 64x64 detail texture.
!   a: 0 x17, 4 y24, 8 dx, 12 dy, 16 map, 20 detail D, 24 dD, 28 lut, 32 ybuf, 36 ybuf_end,
!      40 fbcol, 44 rows (s32 y at every 8th column), 48 detail map
        .align  4
        .global _slice_wide
_slice_wide:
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
        add     r0,r0
        mov.l   r0,@(0,r15)             ! 2 dD
        mov.l   @(40,r4),r0
        mov.l   r0,@(4,r15)             ! fbcol
        mov.l   @(48,r4),r0
        mov.l   r0,@(8,r15)             ! detail
        mov.l   @(36,r4),r0
        mov.l   r0,@(12,r15)            ! end
        mov.l   @(44,r4),r0
        mov.l   r0,@(16,r15)            ! row control points
        mov.w   wide_320,r2
        mov.l   @(20,r4),r3
        mov.l   @(8,r4),r6
        add     r6,r6
        mov.l   @(12,r4),r7
        add     r7,r7
        mov.l   @(16,r4),r8
        mov.l   @(28,r4),r13
        mov.l   @(32,r4),r11
        mov.l   @(4,r4),r5
        mov.l   @(0,r4),r4
wide_seg:
        mov.l   @(16,r15),r0
        mov.l   @r0+,r9                 ! y at the left of the segment
        mov.l   @r0,r10
        mov.l   r0,@(16,r15)
        sub     r9,r10
        shar    r10
        shar    r10                     ! dy per two columns
        mov     r11,r12
        add     #32,r12
        mov.l   r12,@(20,r15)
        .align  2
wide_loop:
        mov.l   @r11,r0
        cmp/gt  r9,r0
        bt      wide_vis
wide_next:
        mov.l   @(0,r15),r0
        add     r6,r4
        add     r7,r5
        add     r0,r3
        add     #8,r11
        cmp/eq  r11,r12
        bf/s    wide_loop
        add     r10,r9
        mov.l   @(12,r15),r0
        cmp/eq  r0,r11
        bf      wide_seg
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
wide_vis:                               ! r0 = old top, r9 = new top
        mov     r9,r14
        cmp/pz  r14
        bt      1f
        mov     #0,r14
1:      mov.l   r14,@r11
        mov.l   r14,@(4,r11)
        shlr16  r14
        shlr16  r0
        mulu.w  r0,r2                   ! bottom row * 320
        sub     r14,r0
        cmp/pl  r0
        bf/s    wide_next
        mov     r0,r14                  ! rows to draw
        mov     r3,r0                   ! detail texel, D = y:16 | x:16
        shlr8   r0
        and     #0xFC,r0
        mov     r0,r12
        mov.l   wide_dm,r0
        and     r3,r0
        shlr16  r0
        or      r12,r0
        mov.l   @(8,r15),r12
        mov.l   @(r0,r12),r12           ! hi: which neighbouring cell, lo: ramp step
        mov.l   wide_my,r1              ! map cell -> hazed colour pair
        mov     r5,r0
        and     r1,r0
        mov.l   wide_mx,r1
        and     r4,r1
        or      r1,r0
        add     r12,r0                  ! jittered cell: soft edges between materials
        shlr16  r0
        mov.w   wide_7ffe,r1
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
        extu.w  r1,r12                  ! four pixels, and the same swapped
        swap.b  r12,r1
        mov.l   r8,@-r15
        mov     r12,r8
        shll16  r8
        or      r8,r12
        mov     r1,r8
        shll16  r8
        or      r8,r1
2:      sub     r2,r0
        dt      r14
        bt/s    3f
        mov.l   r12,@r0
        sub     r2,r0
        dt      r14
        bf/s    2b
        mov.l   r1,@r0
3:      mov.l   @r15+,r8
        bra     wide_next
        mov.l   @(20,r15),r12           ! segment end
wide_320: .word 320
wide_7ffe: .word 0x7FFE
        .align  2
wide_dm: .long  0x3F000000
wide_my: .long  0x7F000000
wide_mx: .long  0x00FE0000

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

! s32 height_row(const RowArgs *a)
!   Projected screen rows of a slice at every 8th column, from bilinear heights in
!   the 1 m map.  Returns the smallest (highest on screen).  A map word read as a
!   number is the height in 1/1024 m; the material in its low bits adds < 6 cm.
!   a: 0 x, 4 y, 8 dx, 12 dy, 16 map, 20 K, 24 S, 28 out, 32 out_end
        .align  4
        .global _height_row
_height_row:
        mov.l   r8,@-r15
        mov.l   r9,@-r15
        mov.l   r10,@-r15
        mov.l   r11,@-r15
        mov.l   r12,@-r15
        mov.l   r13,@-r15
        mov.l   r14,@-r15
        mov.l   @(16,r4),r8
        mov.l   @(20,r4),r9
        mov.l   @(24,r4),r10
        mov.l   @(28,r4),r11
        mov.w   hr_7f00,r13
        mov.l   @(32,r4),r0
        mov.l   r0,@-r15                ! 4: end
        mov.l   hr_big,r0
        mov.l   r0,@-r15                ! 0: minimum
        mov.l   @(8,r4),r6
        mov.l   @(12,r4),r7
        mov.l   @(4,r4),r5
        mov.l   @(0,r4),r4
        .align  2
1:      mov     r5,r1                   ! two map rows
        shlr8   r1
        mov     r1,r2
        and     r13,r1
        add     r8,r1
        mov.w   hr_100,r0
        add     r0,r2
        and     r13,r2
        add     r8,r2
        swap.w  r4,r0                   ! two columns
        and     #127,r0
        add     r0,r0
        mov.w   @(r0,r1),r3             ! a
        mov.w   @(r0,r2),r12            ! c
        add     #2,r0
        and     #0xFE,r0
        extu.w  r3,r3
        mov.w   @(r0,r1),r1             ! b
        extu.w  r12,r12
        mov.w   @(r0,r2),r2             ! d
        extu.w  r1,r1
        mov     r4,r0
        extu.w  r2,r2
        shll16  r0
        shlr    r0                      ! x fraction .31
        sub     r3,r1
        sub     r12,r2
        dmuls.l r0,r1
        mov     r5,r14
        shll16  r14
        sts     mach,r1
        add     r1,r1
        dmuls.l r0,r2
        add     r3,r1                   ! height on the upper row
        shlr    r14                     ! y fraction
        sts     mach,r2
        add     r2,r2
        add     r12,r2
        sub     r1,r2
        dmuls.l r14,r2
        mov     r9,r0
        add     r6,r4
        sts     mach,r2
        add     r2,r2
        add     r1,r2
        mul.l   r10,r2
        mov.l   @r15,r3
        add     r7,r5
        sts     macl,r2
        sub     r2,r0                   ! row = K - H * S
        mov.l   r0,@r11
        cmp/ge  r3,r0
        bt      2f
        mov.l   r0,@r15
2:      mov.l   @(4,r15),r1
        add     #4,r11
        cmp/eq  r1,r11
        bf      1b
        mov.l   @r15+,r0
        add     #4,r15
        mov.l   @r15+,r14
        mov.l   @r15+,r13
        mov.l   @r15+,r12
        mov.l   @r15+,r11
        mov.l   @r15+,r10
        mov.l   @r15+,r9
        rts
        mov.l   @r15+,r8
hr_7f00: .word  0x7F00
hr_100: .word   0x0100
        .align  2
hr_big: .long   0x7FFFFFFF

! u32 spr_cols_*(const SprArgs *a)
!   All columns of one billboard: span, clip against the terrain snapshot, texture run.
!   Returns pixel pairs drawn.  Four versions: plain / mirrored, hazed / near.
!   a: 0 dst column, 4 dst end, 8 u, 12 tpp, 16 ppt, 20 top + 0xffff, 24 span, 28 clip,
!      32 texture, 36 bytes per texture column, 40 last column, 44 haze
        .macro  sprcols name, flip, near
        .align  4
        .global \name
\name:  mov.l   r8,@-r15
        mov.l   r9,@-r15
        mov.l   r10,@-r15
        mov.l   r11,@-r15
        mov.l   r12,@-r15
        mov.l   r13,@-r15
        mov.l   r14,@-r15
        add     #-24,r15                ! 0 h2, 4 last, 8 end, 12 span, 16 tex, 20 count
        mov.l   @(36,r4),r0
        mov.l   r0,@(0,r15)
        mov.l   @(40,r4),r0
        mov.l   r0,@(4,r15)
        mov.l   @(4,r4),r0
        mov.l   r0,@(8,r15)
        mov.l   @(24,r4),r0
        mov.l   r0,@(12,r15)
        mov.l   @(32,r4),r0
        mov.l   r0,@(16,r15)
        mov     #0,r0
        mov.l   r0,@(20,r15)
        mov.l   @(8,r4),r5
        mov.l   @(12,r4),r6
        mov.l   @(16,r4),r7
        mov.l   @(20,r4),r8
        mov.l   @(28,r4),r10
        mov.l   @(44,r4),r14
        mov.w   s320\@,r13
        mov.l   @(0,r4),r4
        .align  2
.Lcol\@:
        mov     r5,r3
        shlr16  r3                      ! texture column
        mov.l   @(4,r15),r1
        cmp/hi  r1,r3
        bt      .Lend\@
        .if     \flip
        sub     r3,r1
        mov     r1,r3
        .endif
        mov     r3,r0
        mov.l   @(12,r15),r2
        add     r0,r0
        mov.w   @(r0,r2),r0             ! first << 8 | last + 1
        tst     #255,r0
        bt      .Lskip\@
        extu.b  r0,r1
        shlr8   r0
        extu.b  r0,r0
        mul.l   r7,r0
        mov.b   @r10,r2
        sts     macl,r0
        add     r8,r0                   ! first row, 16.16 rounded up
        mul.l   r7,r1
        extu.b  r2,r2                   ! terrain already covers from here down
        cmp/pz  r0
        sts     macl,r1
        bt/s    1f
        add     r8,r1
        mov     #0,r0
1:      cmp/pz  r1
        bf      .Lskip\@
        shlr16  r0
        shlr16  r1
        cmp/hi  r2,r1
        bf      1f
        mov     r2,r1
1:      sub     r0,r1                   ! rows to draw
        cmp/pl  r1
        bf      .Lskip\@
        mov     r0,r2
        add     #1,r2
        shll16  r2
        sub     r8,r2
        dmulu.l r2,r6
        mov.l   @(20,r15),r11
        add     r1,r11
        mov.l   r11,@(20,r15)
        sts     mach,r11
        sts     macl,r9
        xtrct   r11,r9                  ! v, 16.16
        mulu.w  r13,r0
        mov.l   @(0,r15),r2
        mov.l   @(16,r15),r11
        sts     macl,r0
        mulu.w  r3,r2
        add     r4,r0
        mov     r0,r3                   ! destination
        sts     macl,r2
        add     r2,r11                  ! texture column
        .if     \near
        shlr    r1
        bf      2f
        mov     r9,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r11),r12
        add     r6,r9
        .if     \flip
        swap.b  r12,r12
        .endif
        mov.w   r12,@r3
        add     r13,r3
2:      tst     r1,r1
        bt      .Lskip\@
3:      mov     r9,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r11),r12
        add     r6,r9
        .if     \flip
        swap.b  r12,r12
        .endif
        mov.w   r12,@r3
        add     r13,r3
        mov     r9,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r11),r12
        add     r6,r9
        .if     \flip
        swap.b  r12,r12
        .endif
        dt      r1
        mov.w   r12,@r3
        bf/s    3b
        add     r13,r3
        .else
3:      mov     r9,r0
        shlr16  r0
        add     r0,r0
        mov.w   @(r0,r11),r12
        add     r6,r9
        tst     r12,r12
        bt      4f
        .if     \flip
        swap.b  r12,r12
        .endif
        add     r14,r12
        mov.w   r12,@r3
4:      dt      r1
        bf/s    3b
        add     r13,r3
        .endif
.Lskip\@:
        mov.l   @(8,r15),r0
        add     #2,r4
        add     #1,r10
        cmp/eq  r0,r4
        bf/s    .Lcol\@
        add     r6,r5
.Lend\@:
        mov.l   @(20,r15),r0
        add     #24,r15
        mov.l   @r15+,r14
        mov.l   @r15+,r13
        mov.l   @r15+,r12
        mov.l   @r15+,r11
        mov.l   @r15+,r10
        mov.l   @r15+,r9
        rts
        mov.l   @r15+,r8
s320\@: .word   320
        .endm
        sprcols _spr_cols, 0, 0
        sprcols _spr_cols_flip, 1, 0
        sprcols _spr_cols_near, 0, 1
        sprcols _spr_cols_near_flip, 1, 1
