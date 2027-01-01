ENTRY(_start)
SECTIONS {
    . = 0x400000;
    .text : { *(.text*) }
    . = ALIGN(4096);
    .rodata : { *(.rodata*) }
    . = ALIGN(4096);
    .data : { *(.data*) }
    .tbss : {
        . = ALIGN(64);
        __tbss_start = .;
        *(.tbss .tbss.*)
        *(.tdata .tdata.*)
        . = ALIGN(64);
        __tbss_end = .;
    }
    .tcb __tbss_end : {
        __tcb = .;
        . += 8;
    }
    .bss : { *(.bss*) *(COMMON) }
    . = ALIGN(4096);
    __heap_start = .;
    .heap (NOLOAD) : { . += 4 * 1024 * 1024; }
    __heap_end = .;
}
