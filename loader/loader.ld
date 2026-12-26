MEMORY
{
	rom (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
	ram (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
	axi_dma (rwx) : ORIGIN = 0x240FDC00, LENGTH = 0x800
}

SECTIONS
{
	.axi_ram (NOLOAD) :
	{
		. = ALIGN(4);
		*(.axi_ram)
		*(.axi_ram*)
		. = ALIGN(4);
	} > axi_dma

	.isr_vector 0x08000000 :
	{
		KEEP(*(.isr_vector .isr_vector.*))
		. = ALIGN(4);
	} > rom

	.loader_api 0x08000400 :
	{
		KEEP(*(.loader_api .loader_api.*))
		. = ALIGN(4);
	} > rom

	.text 0x08000800 :
	{
		*(.text .text.* .gnu.linkonce.t.*)
		*(.glue_7t)
		*(.glue_7)
		*(.rodata .rodata* .gnu.linkonce.r.*)
		. = ALIGN(4);
	} > rom

	.ARM.extab :
	{
		*(.ARM.extab* .gnu.linkonce.armextab.*)
	} > rom

	.ARM.exidx :
	{
		__exidx_start = .;
		*(.ARM.exidx* .gnu.linkonce.armexidx.*)
		__exidx_end = .;
	} > rom

	.init_array :
	{
		. = ALIGN(4);
		PROVIDE_HIDDEN (__preinit_array_start = .);
		KEEP (*(.preinit_array*))
		PROVIDE_HIDDEN (__preinit_array_end = .);

		PROVIDE_HIDDEN (__init_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
		KEEP (*(.init_array .ctors))
		PROVIDE_HIDDEN (__init_array_end = .);
		. = ALIGN(4);
	} > rom

	. = ALIGN(4);
	_etext = .;

	_sidata = LOADADDR(.data);

	.data :
	{
		. = ALIGN(4);
		PROVIDE (_sdata = .);
		*(.data .data.* .gnu.linkonce.d.*)
		. = ALIGN(4);
		PROVIDE (_edata = .);
	} > ram AT > rom

	.bss (NOLOAD) :
	{
		. = ALIGN(4);
		PROVIDE(_sbss = .);
		*(.bss .bss.* .gnu.linkonce.b.*)
		*(COMMON)
		. = ALIGN(4);
		PROVIDE(_ebss = .);
	} > ram

	.stack (NOLOAD) :
	{
		. = ALIGN(8);
		*(.stack .stack.*)
		. = ALIGN(8);
	} > ram

	.heap (NOLOAD) :
	{
		. = ALIGN(8);
		*(.heap .heap.*)
		. = ALIGN(8);
	} > ram

	. = ALIGN(4);
	_end = .;

	ASSERT(SIZEOF(.isr_vector) <= 0x400, "isr_vector overlaps loader API")
	ASSERT(SIZEOF(.loader_api) <= 0x400, "loader API table too large")
	ASSERT(SIZEOF(.axi_ram) <= 0x800, "loader .axi_ram exceeds reserved 2 KB")
}
