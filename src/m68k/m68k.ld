OUTPUT_ARCH(m68k)
ENTRY(_start)
MEMORY { rom (rx) : ORIGIN = 0x880800, LENGTH = 0x5F800
         ram (rwx) : ORIGIN = 0xFFFF0000, LENGTH = 0xFC00 }
SECTIONS {
  .boot : { *(.boot) *(.rodata.rom) . = ALIGN(4); } > rom
  __ram_load = LOADADDR(.ram);
  .ram : { *(.ramhead) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); } > ram AT> rom
  __ram_words = SIZEOF(.ram) / 2;
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ram
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) *(.gnu*) }
}
