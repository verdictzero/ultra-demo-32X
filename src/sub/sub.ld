OUTPUT_ARCH(m68k)
SECTIONS { . = 0;
  .text : { *(.vectors) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); }
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.*) *(COMMON) . = ALIGN(4); __bss_end = .; }
  ASSERT(. < 0x1F000, "sub program too big")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) *(.gnu*) } }
