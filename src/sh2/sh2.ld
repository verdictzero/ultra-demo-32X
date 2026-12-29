OUTPUT_ARCH(sh)
ENTRY(_m_start)
SECTIONS {
  . = 0x06000000;
  .text : { *(.vectors) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(16); }
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.*) *(COMMON) . = ALIGN(16); __bss_end = .; }
  ASSERT(. <= 0x0603EC00, "SDRAM overflow: no room left for the stacks")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) *(.gnu*) } }
