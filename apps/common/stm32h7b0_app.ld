ENTRY(app_start)

MEMORY
{
	itcm (rx)  : ORIGIN = 0x00000000, LENGTH = 64K
	ram  (rwx) : ORIGIN = 0x20008000, LENGTH = 96K
	axi  (rwx) : ORIGIN = 0x24000000, LENGTH = 640K
	axi_dma (rwx) : ORIGIN = 0x240FE400, LENGTH = 0x1C00
}

SECTIONS
{
	.app_header :
	{
		KEEP(*(.app_header))
		. = ALIGN(8);
	} > itcm

	.text :
	{
		*(.text .text.* .gnu.linkonce.t.*)
		*(.glue_7t)
		*(.glue_7)
		*(.rodata .rodata* .gnu.linkonce.r.*)
		. = ALIGN(4);
	} > itcm

	.ARM.extab :
	{
		*(.ARM.extab* .gnu.linkonce.armextab.*)
	} > itcm

	.ARM.exidx :
	{
		__exidx_start = .;
		*(.ARM.exidx* .gnu.linkonce.armexidx.*)
		__exidx_end = .;
	} > itcm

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
	} > itcm

	_sidata = LOADADDR(.data);

	.data :
	{
		. = ALIGN(4);
		PROVIDE (_sdata = .);
		*(.data .data.* .gnu.linkonce.d.*)
		. = ALIGN(4);
		PROVIDE (_edata = .);
	} > ram AT > itcm

	_image_end = LOADADDR(.data) + SIZEOF(.data);

	.bss (NOLOAD) :
	{
		. = ALIGN(4);
		PROVIDE(_sbss = .);
		*(.bss .bss.* .gnu.linkonce.b.*)
		*(COMMON)
		. = ALIGN(4);
		PROVIDE(_ebss = .);
	} > ram

	. = ALIGN(4);
	_end = .;
	_estack = ORIGIN(ram) + LENGTH(ram);

	.axi_ram (NOLOAD) :
	{
		. = ALIGN(4);
		*(.axi_ram)
		*(.axi_ram*)
		. = ALIGN(4);
	} > axi

	.axi_dma (NOLOAD) :
	{
		. = ALIGN(4);
		*(.axi_dma)
		*(.axi_dma*)
		. = ALIGN(4);
	} > axi_dma

	ASSERT(SIZEOF(.app_header) == 32, "app header must be 32 bytes")
	ASSERT(_image_end <= ORIGIN(itcm) + LENGTH(itcm), "app image exceeds ITCM")
	ASSERT(_end <= _estack - 4096, "app RAM overflow: not enough stack")
}
