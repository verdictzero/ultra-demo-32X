| ULTRA DEMO 32X - main 68000 startup.  Entered at 0x880800 from the boot block.
| Everything else runs from work RAM, so the SH-2s never wait for our fetches.
        .section .boot,"ax"
        .globl  _start
_start: move.w  #0x2700,%sr
        lea     0xFFFFFE00,%sp
        move.b  0xA10001,%d0            | TMSS consoles want to see "SEGA"
        andi.b  #15,%d0
        beq.s   1f
        move.l  #0x53454741,0xA14000
1:      lea     __ram_load,%a0
        lea     0xFFFF0000,%a1
        move.l  #__ram_words,%d0
2:      move.w  (%a0)+,(%a1)+
        subq.l  #1,%d0
        bne.s   2b
        lea     __bss_start,%a1
        lea     __bss_end,%a0
3:      clr.w   (%a1)+
        cmpa.l  %a0,%a1
        blo.s   3b
        jmp     main

        .section .ramhead,"ax"
        jmp     vint_entry              | 0xFF0000  level 6
        jmp     rte_entry               | 0xFF0006  level 4
        jmp     exc_entry               | 0xFF000C  exceptions
        .text
vint_entry:
        movem.l %d0-%d7/%a0-%a6,-(%sp)
        jsr     vint
        movem.l (%sp)+,%d0-%d7/%a0-%a6
rte_entry:
        rte
exc_entry:
        move.l  #0xC0000000,0xC00004    | red screen: something went badly wrong
        move.w  #0x000E,0xC00000
        bra.s   exc_entry

| cartridge assets, read by the CPU through the fixed 0x880000 window
        .section .rodata.rom,"a"
        .macro  asset name, file
        .balign 2
        .globl  \name, \name\()_end
\name:  .incbin "\file"
\name\()_end:
        .balign 2
        .endm
        asset   a_tiles, "build/md_tiles.bin"
        asset   a_clouds_fb, "build/clouds_fb.bin"
        asset   a_cloud_a, "build/cloud_a.bin"
        asset   a_cloud_b, "build/cloud_b.bin"
        asset   a_pcm, "build/pcm_wave.bin"
        asset   a_sub, "build/sub.bin"
        asset   a_z80, "build/z80.bin"
