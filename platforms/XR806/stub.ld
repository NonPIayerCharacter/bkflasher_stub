MEMORY
{
	RAM (rwx) : ORIGIN = 0x00201000, LENGTH = 256K
}

ENTRY(Reset_Handler)

SECTIONS
{
	.text ORIGIN(RAM) : ALIGN(4)
	{
		KEEP(*(.Reset_Handler))
		*(.text*)
		*(.rodata*)
	} > RAM
	
	.data : ALIGN(4)
	{
		*(.data*)
	} > RAM
	
	.bss (NOLOAD) : ALIGN(4)
	{
		__bss_start__ = .;
		*(.bss*)
		__bss_end__ = .;
	} > RAM
	
	.dram1 (NOLOAD) :
	{
		*(.dram1*)
	} > RAM
	
	.dram2 (NOLOAD) :
	{
		*(.dram2*)
	} > RAM
	
	__StackTop = ORIGIN(RAM) + LENGTH(RAM);
	/DISCARD/ :
	{
		*(.ARM.exidx*)
		*(.ARM.extab*)
		*(.comment*)
		*(.note*)
	}
}
SECTIONS
{
	HAL_CCM_BusGetAPBSClock = 0xd671;
	memcpy = 0x21759;
	memset = 0x217a7;
	sha256_done = 0x1b7db;
	sha256_init = 0x1b6ed;
	sha256_process = 0x1b745;
}
