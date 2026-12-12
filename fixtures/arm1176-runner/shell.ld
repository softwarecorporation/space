/* exec-child.S embeds the complete linked payload at 0x1000 + 1024. */
SECTIONS {
    . = 0x1400;
    .text : { *(.text.entry) *(.text*) *(.rodata*) }
    /DISCARD/ : { *(.ARM.exidx*) }
}
