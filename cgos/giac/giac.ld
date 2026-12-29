/* V200GIAC: the giac part's image (giac_part.h): it runs where it is in flash, a page of 4 KiB at a time wherever the file system has
   it, at GIAC_PART_BASE; its variables are RAM that CG100+ gives it, at the addresses behind */
OUTPUT_ARCH(sh4)
OUTPUT_FORMAT(elf32-sh)
ENTRY(_giac_part)
SECTIONS
{
    . = 0x01000000;
    .text : {
        KEEP(*(.giac_head))
        . = ALIGN(4);
        _giac_ctors = . ;
        KEEP(*(.ctors .ctors.*))
        _giac_ctors_end = . ;
        *(.text .text.*)
    }
    .rodata : SUBALIGN(4) { *(.rodata.4) *(.rodata .rodata.*) . = ALIGN(4); }
    _giac_init = . ;
    /* (linked to where they are used, kept in the image's last bytes) */
    . = ALIGN(_giac_init + SIZEOF(.data), 4096);
    _giac_image_end = . ;
    _giac_vars = . ;
    .data : AT(_giac_init) { *(.data .data.*) *(.data.4) . = ALIGN(4); }
    _giac_init_len = ABSOLUTE(SIZEOF(.data));
    .bss (NOLOAD) : { *(.bss .bss.* COMMON) . = ALIGN(4096); }
    . = ALIGN(4096);
    _giac_vars_end = . ;
    ASSERT(_giac_vars_end - 0x01000000 <= 0x00600000, "giac: more than GIAC_PART_MAX")
    /DISCARD/ : { *(.dtors .dtors.*) *(.jcr) *(.eh_frame_hdr) *(.eh_frame) *(.comment) *(.gint.*) }
}
