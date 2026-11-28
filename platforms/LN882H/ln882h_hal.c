#include "../hal_generic.h"

#define AWO_REG(offset) LN882H_REG32(LN882H_SYSC_AWO_BASE + (offset))
#define CMP_REG(offset) LN882H_REG32(LN882H_SYSC_CMP_BASE + (offset))
#define UART_REG(offset) LN882H_REG32(LN882H_UART0_BASE + (offset))
#define EFUSE_REG(offset) LN882H_REG32(LN882H_EFUSE_BASE + (offset))

extern int main(void);

static uint32_t apb0_clock_hz;

static void register_field_write(uint32_t address, uint32_t mask, uint32_t value)
{
	uint32_t reg = LN882H_REG32(address);
	LN882H_REG32(address) = (reg & ~mask) | (value & mask);
}

static void gpioa_direction_input(uint32_t pin)
{
	LN882H_REG32(LN882H_GPIOA_BASE + LN882H_GPIOA_DDR) &= ~pin;
}

static void gpioa_select_uart(uint32_t pin, uint32_t function)
{
	uint32_t shift = (pin == (1u << 2)) ? 16u : 24u;
	uint32_t mask = 0x3fu << shift;
	uint32_t mux = CMP_REG(LN882H_CMP_FUNC_ISEL0);

	CMP_REG(LN882H_CMP_FUNC_ISEL0) = (mux & ~mask) | ((function & 0x3fu) << shift);
}

static void gpioa_enable_uart_pin(uint32_t pin)
{
	gpioa_direction_input(pin);
	CMP_REG(LN882H_CMP_FUNC_EN) |= pin;
}

static void uart_baud_set(uint32_t baud)
{
	/* LN882H OVER8 divisor formula used by the vendor HAL. */
	UART_REG(LN882H_UART_BRR) = apb0_clock_hz / (baud >> 4);
}

void uart_putc(uint8_t b)
{
	while ((UART_REG(LN882H_UART_ISR) & LN882H_UART_ISR_TXE) == 0u) { }
	UART_REG(LN882H_UART_TDR) = b;
}

int8_t uart_getc_timeout(uint8_t *out, uint32_t loops)
{
	while (loops-- != 0u) {
		if (UART_REG(LN882H_UART_ISR) & LN882H_UART_ISR_RXNE) {
			*out = (uint8_t)UART_REG(LN882H_UART_RDR);
			return 1;
		}
	}
	return 0;
}

void uart_set_baud(uint32_t baud)
{
	uart_baud_set(baud);
}

void uart_init(void)
{
	gpioa_select_uart(1u << 3, LN882H_UART0_RX_FUNC);
	gpioa_select_uart(1u << 2, LN882H_UART0_TX_FUNC);
	gpioa_enable_uart_pin(1u << 2);
	gpioa_enable_uart_pin(1u << 3);

	CMP_REG(LN882H_CMP_SW_CLKG) |= 1u << 10; /* UART0 peripheral clock gate. */
	for (volatile uint32_t i = 0; i < 20u; ++i) __asm volatile ("nop");

	/* 8 data bits, no parity, one stop bit, OVER8 sampling. */
	UART_REG(LN882H_UART_CR1) = 0u;
	UART_REG(LN882H_UART_CR1) |= 1u << 15;
	register_field_write(LN882H_UART0_BASE + LN882H_UART_CR2, 3u << 12, 0u);
	uart_baud_set(115200u);
	UART_REG(LN882H_UART_CR1) |= 1u << 2;
	UART_REG(LN882H_UART_CR1) |= 1u << 3;
	UART_REG(LN882H_UART_CR1) |= 1u;
	uart_putc(0x06);
}

int crc32_memory(uint32_t addr, uint32_t len, uint32_t *result)
{
	*result = ln_crc32_signle_cal((uint8_t *)addr, len);
	return 1;
}

uint16_t crc16_xmodem(const uint8_t *data, uint32_t len)
{
	return crc16_ccitt((const char *)data, (int)len);
}

int read_efuse(void)
{
	uint32_t *buf = (uint32_t *)cmd_buf;
	for (uint32_t i = 0; i < 8u; ++i) {
		EFUSE_REG(LN882H_EFUSE_RD_TRIG) = 1u;
		while (EFUSE_REG(LN882H_EFUSE_STATUS) & 1u) { }
		buf[i] = EFUSE_REG(LN882H_EFUSE_SHADOW + i * 4u);
	}
	for (uint32_t i = 8; i < 16u; ++i) {
		EFUSE_REG(LN882H_EFUSE_RD_TRIG) = 1u;
		while (EFUSE_REG(LN882H_EFUSE_STATUS) & 1u) { }
		buf[i] = EFUSE_REG(LN882H_EFUSE_CORRECT + (i - 8u) * 4u);
	}
	return 64;
}

uint8_t get_chip_data(void)
{
	WRITE_REG32(cmd_buf, 0xA40B7429); /* LN882H */
	return 4;
}

void Reset_Handler(void)
{
	__asm volatile ("cpsid i");
#ifdef __ARM_FP
	OR_REG32(0xE000ED88, 0xFu << 20);
#endif
	extern uint8_t __bss_start__[];
	extern uint8_t __bss_end__[];
	memset((void *)__bss_start__, 0, (size_t)(__bss_end__ - __bss_start__));

	/* Keep the board's established analog and supply settings. */
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_PMU_REG, 3u << 8, 1u << 8); /* R_VTRIM = 1 */
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_PMU_REG, 7u << 16, 3u << 16); /* XTAL LDO */
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_PMU_REG, 0x7fu << 24, 0u); /* XTAL cap */
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_PMU_REG, 3u << 20, 0u); /* XTAL IBSEL */
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_VSET, 7u << 9, 7u << 9);
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_VSET, 7u << 3, 7u << 3);
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_VSET, 7u << 12, 7u << 12);
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_SLEEP_CFG_HI, 1u << 15, 0u);
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_PMU_REG, 3u << 11, 1u << 11); /* BOD threshold */

	/* Preserve the original PLL x4, HCLK /1, APB0 /4 clock configuration. */
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_CLK_SEL, 1u, 1u);
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_SYSPLL_CTRL, 0x1fu, 8u);
	register_field_write(LN882H_SYSC_CMP_BASE + LN882H_CMP_DIV_PARA, 0x0fu, 3u);
	register_field_write(LN882H_SYSC_AWO_BASE + LN882H_AWO_DIV_PARA, 0x0fu, 0u);
	register_field_write(LN882H_SYSC_CMP_BASE + LN882H_CMP_DIV_PARA, 1u << 4, 0u);
	AWO_REG(LN882H_AWO_DIV_UPDATE) |= 1u;
	CMP_REG(LN882H_CMP_DIV_UPDATE) |= 1u;
	CMP_REG(LN882H_CMP_DIV_UPDATE) |= 1u << 5;
	apb0_clock_hz = 40000000u * 8u / 2u / 4u;
	main();
}

void Default_Handler(void)
{
	while (1) { }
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
	.boot_hearder_crc = 0,
};
