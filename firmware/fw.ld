OUTPUT_FORMAT("elf32-littlearm")
ENTRY(_start)
/* Internal RAM: 0x70008000 USB helper | 0x70008400 drawing and hardware code | stack | 0x7000CFC0 kept settings
   Big memory (4 MB at 0, switched on by run.py): 0x10000 pictures and apps | off-screen picture | 0x100000 kept notes */
SECTIONS {
	. = 0x00010000;
	.art : { *(.art) *(.cold .cold.*) . = ALIGN(4); }
	.far (NOLOAD) : { *(.far) }
	ASSERT(. <= 0x00100000, "pictures and apps too big")
	. = 0x00100000;
	.kept (NOLOAD) : { *(.kept) }
	. = 0x70008400;
	.text : { *(.text._start) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); __bss = .; }
	.bss (NOLOAD) : { *(.bss .bss.* COMMON) . = ALIGN(4); __end = .; }
	ASSERT(__end <= 0x7000C900, "firmware too big for internal memory")
	/DISCARD/ : { *(.ARM.*) *(.comment) *(.note.*) }
}
