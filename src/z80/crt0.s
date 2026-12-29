; ULTRA DEMO 32X - Z80 startup
        .module crt0
        .globl  _main
        .area   _HEADER (ABS)
        .org    0
        di
        ld      sp,#0x1FE0
        im      1
        jp      _main
        .org    0x38
        push    af
        ld      a,#1
        ld      (_tick),a
        pop     af
        ei
        reti
        .area   _CODE
        .area   _DATA
_tick:: .ds     1
