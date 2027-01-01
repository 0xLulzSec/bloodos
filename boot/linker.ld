ENTRY(_start)

SECTIONS
{
    . = 0x100000;

    .multiboot : {
        KEEP(*(.multiboot))
    }

    .text ALIGN(4096) : {
        __text_start = .;
        *(.text .text.*)
        __text_end = .;
    }

    .rodata ALIGN(4096) : {
        *(.rodata .rodata.*)
        __rodata_end = .;
    }

    .data ALIGN(4096) : {
        *(.data .data.*)
    }

    .tbss : {
        . = ALIGN(64);
        __tbss_start = .;
        __blood_tls_base = .;
        *(.tbss .tbss.*)
        *(.tdata .tdata.*)
        /* Pad so TP (__tbss_end) is 64-aligned: runtime uses movaps on
         * TLS cells, variant-II offsets are relative to TP. */
        . = ALIGN(64);
        __tbss_end = .;
    }

    /* Thread control block word at FS base: variant-II TLS expects *TP == TP. */
    .tcb __tbss_end : {
        __tcb = .;
        . += 8;
    }

    .bss : {
        __bss_start = .;
        *(COMMON)
        *(.bss .bss.*)
        __bss_end = .;
    }

    /* 32 MiB kernel heap for the Blood allocator shim (alloc.c). */
    .heap (TYPE = SHT_NOBITS) : {
        . = ALIGN(4096);
        __heap_start = .;
        . += 0x2000000;
        __heap_end = .;
        __kernel_end = .;
    }

    /DISCARD/ : {
        *(.init_array .init_array.*)
        *(.fini_array .fini_array.*)
        *(.eh_frame .eh_frame_hdr)
        *(.note .note.*)
        *(.comment)
    }
}
