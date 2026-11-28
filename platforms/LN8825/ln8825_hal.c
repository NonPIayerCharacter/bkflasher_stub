#include "../hal_generic.h"

void uart_putc(uint8_t b)
{
	while(!(LN8825_UART_REG(LN8825_UART_LSR) & LN8825_UART_LSR_TX_EMPTY));
	LN8825_UART_REG(LN8825_UART_RBR_THR_DLL) = b;
}

int8_t uart_getc_timeout(uint8_t* out, uint32_t loops)
{
	while(loops--)
	{
		if(LN8825_UART_REG(LN8825_UART_LSR) & LN8825_UART_LSR_DATA_READY)
		{
			*out = (uint8_t)LN8825_UART_REG(LN8825_UART_RBR_THR_DLL);
			return 1;
		}
	}
	return 0;
}

void uart_set_baud(uint32_t baud)
{
	uint32_t temp_cal = APBUS0_CLOCK / (baud >> 1U);
	/* The vendor LL setter declines to change DLAB while status bit 0 is set. */
	if(!(LN8825_UART_REG(LN8825_UART_STATUS) & LN8825_UART_STATUS_BUSY))
		LN8825_UART_REG(LN8825_UART_LCR) |= LN8825_UART_LCR_DLAB;
	LN8825_UART_REG(LN8825_UART_RBR_THR_DLL) = (temp_cal >> 5U) & 0xff;
	LN8825_UART_REG(LN8825_UART_DLH) = (temp_cal >> 13U) & 0xff;
	LN8825_UART_REG(LN8825_UART_DLF) = (temp_cal & 1U) ? (((temp_cal >> 1) & 0x0f) + 1U) : ((temp_cal >> 1) & 0x0f);
	if(!(LN8825_UART_REG(LN8825_UART_STATUS) & LN8825_UART_STATUS_BUSY))
		LN8825_UART_REG(LN8825_UART_LCR) &= ~LN8825_UART_LCR_DLAB;
}

void uart_init(void)
{
	/* Preserve SDK call order: RX selector 5 on pad 18, then TX selector 4 on pad 19. */
	uint32_t mux = LN8825_CMP_REG(LN8825_SYSCON_FUNC_IO_MUX);
	LN8825_CMP_REG(LN8825_SYSCON_FUNC_IO_MUX) = (mux & ~(0x3fu << 16)) | (5u << 16);
	LN8825_CMP_REG(LN8825_SYSCON_FUNC_IO_SEL) |= (1u << 18);
	mux = LN8825_CMP_REG(LN8825_SYSCON_FUNC_IO_MUX);
	LN8825_CMP_REG(LN8825_SYSCON_FUNC_IO_MUX) = (mux & ~(0x3fu << 24)) | (4u << 24);
	LN8825_CMP_REG(LN8825_SYSCON_FUNC_IO_SEL) |= (1u << 19);
	LN8825_CMP_REG(LN8825_SYSCON_PERIPH_RESET) = 0xffffffffu & ~(1u << 9);
	__asm volatile("nop\nnop");
	LN8825_CMP_REG(LN8825_SYSCON_PERIPH_RESET) = 0xffffffffu;
	LN8825_UART_REG(LN8825_UART_IER_FCR) |= LN8825_UART_IER_ENABLE;
	uart_set_baud(115200);
	LN8825_UART_REG(LN8825_UART_LCR) = (LN8825_UART_REG(LN8825_UART_LCR) & ~0x0fu) | LN8825_UART_LCR_WORD8;
	LN8825_UART_REG(LN8825_UART_IER_FCR) &= ~(LN8825_UART_IER_ENABLE | (1u << 5));
}

int crc32_memory(uint32_t addr, uint32_t len, uint32_t* result)
{
	*result = ln_crc32_signle_cal((uint8_t*)addr, len);
	return 1;
}

uint16_t crc16_xmodem(const uint8_t* data, uint32_t len)
{
	return crc16_ccitt(data, len);
}

int read_efuse(void)
{
	uint32_t* buf = (uint32_t*)cmd_buf;
	for(int i = 0; i < 8; ++i)
	{
		LN8825_EFUSE_REG(LN8825_EFUSE_READ_CTRL) = LN8825_EFUSE_READ_ENABLE;
		while(LN8825_EFUSE_REG(LN8825_EFUSE_STATUS) & LN8825_EFUSE_BUSY);
		buf[i] = LN8825_EFUSE_REG(LN8825_EFUSE_SHADOW + i * 4);
	}
	for(int i = 8; i < 16; ++i)
	{
		LN8825_EFUSE_REG(LN8825_EFUSE_READ_CTRL) = LN8825_EFUSE_READ_ENABLE;
		while(LN8825_EFUSE_REG(LN8825_EFUSE_STATUS) & LN8825_EFUSE_BUSY);
		buf[i] = LN8825_EFUSE_REG(LN8825_EFUSE_CORRECT + (i - 8) * 4);
	}
	return 64;
}

uint8_t get_chip_data(void)
{
	WRITE_REG32(cmd_buf, 0x8ABF79A8); // LN8825
	return 4;
}

extern int main(void);

void Reset_Handler(void)
{
	__asm volatile("cpsid i");
#ifdef __ARM_FP
	OR_REG32(0xE000ED88, 0xF << 20);
#endif
	extern uint8_t __bss_start__[];
	extern uint8_t __bss_end__[];
	memset((void*)__bss_start__, 0, (__bss_end__ - __bss_start__));
	LN8825_AWO_REG(LN8825_SYSCON_SYSCLK_SEL) = (LN8825_AWO_REG(LN8825_SYSCON_SYSCLK_SEL) & ~1u) | 1u;
	LN8825_AWO_REG(LN8825_SYSCON_HCLK_DIV) = (LN8825_AWO_REG(LN8825_SYSCON_HCLK_DIV) & ~0x0fu) | ((SOURCE_CLOCK / AHBUS_CLOCK) - 1u);
	LN8825_AWO_REG(LN8825_SYSCON_UPDATE) = 1u;
	LN8825_CMP_REG(LN8825_SYSCON_PCLK0_DIV) = (LN8825_CMP_REG(LN8825_SYSCON_PCLK0_DIV) & ~0x0fu) | ((AHBUS_CLOCK / APBUS0_CLOCK) - 1u);
	LN8825_CMP_REG(LN8825_SYSCON_UPDATE) = 1u;
	LN8825_AWO_REG(LN8825_SYSCON_PCLK1_DIV) = (LN8825_AWO_REG(LN8825_SYSCON_PCLK1_DIV) & ~0xf0u) | (((AHBUS_CLOCK / APBUS1_CLOCK) - 1u) << 4);
	LN8825_AWO_REG(LN8825_SYSCON_UPDATE) = 2u;
	LN8825_AWO_REG(LN8825_SYSCON_32K_CAL) &= ~(1u << 15);
	//HAL_SYSCON_PmuCfg();
	LN8825_AWO_REG(LN8825_SYSCON_CPU_RESET_MASK) &= ~(1u << 2);
	main();
}

void Default_Handler(void)
{
	while(1);
}

const void* __Vectors[240] __attribute__((section(".vectors"))) = {
	(void*)(&__StackTop),                     /* (0x00)Top of Stack                   */
	Reset_Handler,                            /* (0x04)IRQ -15  Reset Handler         */
	Default_Handler,                          /* (0x08)IRQ -14  NMI Handler           */
	Default_Handler,                          /* (0x0C)IRQ -13  Hard Fault Handler    */
	Default_Handler,                          /* (0x10)IRQ -12  MPU Fault Handler     */
	Default_Handler,                          /* (0x14)IRQ -11  Bus Fault Handler     */
	Default_Handler,                          /* (0x18)IRQ -10  Usage Fault Handler   */
	0,                                        /* (0x1C)IRQ -9   Reserved              */
	0,                                        /* (0x20)IRQ -8   Reserved              */
	0,                                        /* (0x24)IRQ -7   Reserved              */
	0,                                        /* (0x28)IRQ -6   Reserved              */
	Default_Handler,                          /* (0x2C)IRQ -5   SVCall Handler        */
	Default_Handler,                          /* (0x30)IRQ -4   Debug Monitor Handler */
	0,                                        /* (0x34)IRQ -3   Reserved              */
	Default_Handler,                          /* (0x38)IRQ -2   PendSV Handler        */
	Default_Handler,                          /* (0x3C)IRQ -1   SysTick Handler       */

	/* Interrupts */
	Default_Handler,                          /* (0x40)IRQ0  */
	Default_Handler,                          /* (0x44)IRQ1  */
	Default_Handler,                          /* (0x48)IRQ2  */
	Default_Handler,                          /* (0x4C)IRQ3  */
	Default_Handler,                          /* (0x50)IRQ4  */
	Default_Handler,                          /* (0x54)IRQ5  */
	Default_Handler,                          /* (0x58)IRQ6  */
	Default_Handler,                          /* (0x5C)IRQ7  */
	Default_Handler,                          /* (0x60)IRQ8  */
	Default_Handler,                          /* (0x64)IRQ9  */
	Default_Handler,                          /* (0x68)IRQ10 */
	Default_Handler,                          /* (0x6C)IRQ11 */
	Default_Handler,                          /* (0x70)IRQ12 */
	Default_Handler,                          /* (0x74)IRQ13 */
	Default_Handler,                          /* (0x78)IRQ14 */
	Default_Handler,                          /* (0x7C)IRQ15 */
	Default_Handler,                          /* (0x80)IRQ16 */
	Default_Handler,                          /* (0x84)IRQ17 */
	Default_Handler,                          /* (0x88)IRQ18 */
	Default_Handler,                          /* (0x8C)IRQ19 */
	Default_Handler,                          /* (0x90)IRQ20 */
	Default_Handler,                          /* (0x94)IRQ21 */
	Default_Handler,                          /* (0x98)IRQ22 */
	Default_Handler,                          /* (0x9C)IRQ23 */
	Default_Handler,                          /* (0xA0)IRQ24 */
	Default_Handler,                          /* (0xA4)IRQ25 */
	Default_Handler,                          /* (0xA8)IRQ26 */
	Default_Handler,                          /* (0xAC)IRQ27 */
	Default_Handler,                          /* (0xB0)IRQ28 */
	Default_Handler,                          /* (0xB4)IRQ29 */
	Default_Handler,                          /* (0xB8)IRQ30 */
	Default_Handler,                          /* (0xBC)IRQ31 */
	Default_Handler,                          /* (0xC0)IRQ32 */
	Default_Handler,                          /* (0xC4)IRQ33 */
	Default_Handler,                          /* (0xC8)IRQ34 */
	Default_Handler,                          /* (0xCC)IRQ35 */
	Default_Handler,                          /* (0xD0)IRQ36 */
	Default_Handler,                          /* (0xD4)IRQ37 */
};

#pragma pack(4)
typedef struct
{
	uint8_t*  bootram_target_addr; // bootram load addr
	uint16_t  bootram_bin_length;  // Tools build
	uint16_t  bootram_crc_offset;  // >= (sizeof(boot_header_t) + sizeof(boot_header_ext_t))
	uint32_t  bootram_crc_value;   // Tools build (Depends on the bootram_crc_offset.)
	uint32_t* bootram_vector_addr; // bootram vector addr (At least 256 Byte aligned.)
	uint32_t  crp_flag;            // Tools build
	uint32_t  boot_hearder_crc;    // Tools build
} boot_header_t;
#pragma pack()

__attribute__((section(".boot_header"), used)) const boot_header_t boot_header = {
	.bootram_target_addr = (uint8_t*)BOOTRAM_BASE,
	.bootram_bin_length = 0,
	.bootram_crc_offset = 0,
	.bootram_crc_value = 0x0,
	.bootram_vector_addr = (uint32_t*)&__Vectors,
	.crp_flag = 0x0,
	.boot_hearder_crc = 0xCB7722EB,
};
