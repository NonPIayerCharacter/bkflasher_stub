OUTPUT_ARCH( "riscv" )

ENTRY( Reset_Handler )

MEMORY
{
    ram   (wxa!ri) : ORIGIN = 0x20002000, LENGTH = 280K
}


SECTIONS
{
	__stack_size = 16K;
	.text ORIGIN(ram) : ALIGN(4)
	{
		KEEP(*(SORT_NONE(.init)))
		*(.text*)
		*(.rodata*)
	} > ram


	.data :
	{
		*(.data .data.*)
		PROVIDE( __global_pointer$ = .);
	} >ram

	. = ALIGN(4);
	.bss (NOLOAD) : ALIGN(4)
	{
		__bss_start__ = .;
		*(.bss*)
		__bss_end__ = .;
	} > ram

	. = ALIGN(8);

	.stack ORIGIN(ram) + LENGTH(ram) - __stack_size :
	{
		. = __stack_size;
		PROVIDE( _sp = . );
	} >ram
}
