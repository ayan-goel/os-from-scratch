ENTRY(_start)
PHDRS {
  code PT_LOAD FLAGS(5);
  data PT_LOAD FLAGS(6);
}
SECTIONS {
 . = 0x80000000;
 .text : { *(.text.boot) *(.text*) *(.rodata*) } :code
 . = ALIGN(4096);
 .data : { *(.data*) } :data
 .bss (NOLOAD) : { *(.bss*) *(COMMON) } :data
 ASSERT(. <= 0x80100000, "application exceeds 1 MiB load area")
}
