ENTRY(_start)
PHDRS {
  code PT_LOAD FLAGS(5);
  data PT_LOAD FLAGS(6);
  tls PT_TLS FLAGS(4);
}
SECTIONS {
 . = 0x80000000;
 .text : { *(.text.boot) *(.text*) *(.rodata*) } :code
 . = ALIGN(4096);
 .data : { *(.data*) *(.got*) } :data
 . = ALIGN(16);
 .tdata : { __tdata = .; *(.tdata*) } :data :tls
 .tbss (NOLOAD) : { *(.tbss*) } :data :tls
 . += SIZEOF(.tbss);
 .bss (NOLOAD) : { *(.bss*) *(COMMON) } :data
 ASSERT(. <= 0x80100000, "game exceeds ELF load area")
}
