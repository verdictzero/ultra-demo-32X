! ULTRA DEMO 32X - SH-2 startup, vectors and interrupt glue (both CPUs)
        .section .vectors,"ax"
        .equ    M_STACK, 0x0603F400
        .equ    S_STACK, 0x0603FC00
        .macro  vectab start, stack, err, i67, i68, i70, i71, dma
        .long   \start, \stack, \start, \stack
        .long   \err, 0, \err, 0, 0, \err, \err, \err, \err
        .rept   19
        .long   0
        .endr
        .rept   32
        .long   \err
        .endr
        .long   \err, \err, \err, \i67, \i68, \err, \i70, \i71
        .long   \dma                    ! vector 72: DMA channel 1 end
        .long   wdt                     ! vector 73: profiling clock overflow
        .endm
        .global _m_vbr, _s_vbr
_m_vbr: vectab  _m_start, M_STACK, m_err, m_err, m_cmd, m_vint, m_vres, m_err
_s_vbr: vectab  _s_start, S_STACK, s_err, s_err, s_err, s_err, s_vres, s_dma

        .text
        .align  2
        .global _m_start, _s_start
_m_start:
        mov.l   k_intclr,r1             ! acknowledge anything left pending
        mov     #0,r0
        mov     #5,r2
1:      mov.w   r0,@r1
        add     #2,r1
        dt      r2
        bf      1b
        mov.l   k_mstk,r15
        mov.l   k_ccr,r1                ! cache off and purged
        mov     #0x10,r0
        mov.b   r0,@r1
        mov.l   k_frt,r1                ! free-running timer: clock/32, drives the
        mov     #0,r0                   ! interrupt workaround pin as well
        mov.b   r0,@(0,r1)
        mov     #0xE2,r0
        mov.b   r0,@(7,r1)
        mov     #1,r0
        mov.b   r0,@(6,r1)
        mov.l   k_bss,r1                ! clear BSS
        mov.l   k_bsse,r2
        mov     #0,r0
1:      mov.l   r0,@r1
        add     #4,r1
        cmp/hs  r2,r1
        bf      1b
        mov.l   k_comm,r1               ! wait for the 68000 to clear "M_OK"
1:      mov.l   @r1,r0
        nop
        nop
        nop
        tst     r0,r0
        bf      1b
        mov     #0,r0
        mov.l   r0,@(4,r1)              ! ... then release the slave
        mov     #0x11,r0
        mov.l   k_ccr,r1
        mov.b   r0,@r1
        mov.l   k_mmain,r0
        mov.l   k_mgbr,r1
        ldc     r1,gbr
        jsr     @r0
        nop
2:      bra     2b
        nop

_s_start:
        mov.l   k_sstk,r15
        mov.l   k_ccr,r1
        mov     #0x10,r0
        mov.b   r0,@r1
        mov.l   k_frt,r1
        mov     #0,r0
        mov.b   r0,@(0,r1)
        mov     #0xE2,r0
        mov.b   r0,@(7,r1)
        mov     #1,r0
        mov.b   r0,@(6,r1)
        mov.l   k_comm,r1
1:      mov.l   @(4,r1),r0              ! wait for the master to clear "S_OK"
        nop
        nop
        nop
        tst     r0,r0
        bf      1b
        mov     #0x11,r0
        mov.l   k_ccr,r1
        mov.b   r0,@r1
        mov.l   k_smain,r0
        mov.l   k_sgbr,r1
        ldc     r1,gbr
        jsr     @r0
        nop
2:      bra     2b
        nop
        .align  2
k_intclr: .long 0x20004014
k_mstk: .long   M_STACK
k_sstk: .long   S_STACK
k_ccr:  .long   0xFFFFFE92
k_frt:  .long   0xFFFFFE10
k_bss:  .long   __bss_start
k_bsse: .long   __bss_end
k_comm: .long   0x20004020
k_mgbr: .long   0x0603FE00             ! per-CPU data, see now() in mars.h
k_sgbr: .long   0x0603FE10
k_mmain: .long  _master_main
k_smain: .long  _slave_main

m_err:  bra     m_err
        nop
s_err:  bra     s_err
        nop

! Interrupt wrapper.  The SH7604 can miss an external interrupt unless the FRT
! compare output is toggled around the acknowledge, hence the TOCR writes.
        .macro  isr name, func
        .align  2
\name:  mov.l   r0,@-r15
        mov.l   r1,@-r15
        mov.l   r2,@-r15
        mov.l   r3,@-r15
        mov.l   r4,@-r15
        mov.l   r5,@-r15
        mov.l   r6,@-r15
        mov.l   r7,@-r15
        sts.l   pr,@-r15
        sts.l   mach,@-r15
        sts.l   macl,@-r15
        stc.l   gbr,@-r15
        mov.l   9f,r1
        mov     #0xE0,r0
        mov.b   r0,@r1
        mov.l   8f,r0
        jsr     @r0
        nop
        mov.l   9f,r1
        mov     #0xE2,r0
        mov.b   r0,@r1
        mov.b   @r1,r0
        ldc.l   @r15+,gbr
        lds.l   @r15+,macl
        lds.l   @r15+,mach
        lds.l   @r15+,pr
        mov.l   @r15+,r7
        mov.l   @r15+,r6
        mov.l   @r15+,r5
        mov.l   @r15+,r4
        mov.l   @r15+,r3
        mov.l   @r15+,r2
        mov.l   @r15+,r1
        mov.l   @r15+,r0
        rte
        nop
        .align  2
8:      .long   \func
9:      .long   0xFFFFFE17
        .endm
        isr     m_vint, _master_vint
        isr     m_cmd, _master_cmd
        isr     s_dma, _slave_dma

        .align  2
wdt:    mov.l   r0,@-r15                ! another 256 ticks have gone by
        mov.l   r1,@-r15
        mov.l   @(0,gbr),r0
        add     #1,r0
        mov.l   r0,@(0,gbr)
        mov.l   w_csr,r1
        mov.b   @r1,r0                  ! read, then clear the overflow flag
        mov.w   w_val,r0
        mov.w   r0,@r1
        mov.l   @r15+,r1
        mov.l   @r15+,r0
        rte
        nop
w_val:  .word   0xA53B
        .align  2
w_csr:  .long   0xFFFFFE80
        .align  2
m_vres: mov.l   v_clr,r1                ! console reset button: start over
        mov     #0,r0
        mov.w   r0,@r1
        mov.l   v_ms,r0
        jmp     @r0
        nop
s_vres: mov.l   v_clr,r1
        mov     #0,r0
        mov.w   r0,@r1
        mov.l   v_ss,r0
        jmp     @r0
        nop
        .align  2
v_clr:  .long   0x20004014
v_ms:   .long   _m_start
v_ss:   .long   _s_start
