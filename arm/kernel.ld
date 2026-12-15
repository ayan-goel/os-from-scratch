ENTRY(_start)
SECTIONS {
    . = 0x40080000;
    .text : { KEEP(*(.boot)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss (NOLOAD) : ALIGN(4096) {
        __bss = .;
        *(.bss*) *(COMMON)
        . = ALIGN(16);
        __end = .;
        . += 65536;
        __stack = .;
    }
    ASSERT(__stack < 0x50000000, "kernel exceeds virt RAM")
}
