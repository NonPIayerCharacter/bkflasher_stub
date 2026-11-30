#ifndef LN882H_HAL_H
#define LN882H_HAL_H

#include <stdbool.h>
#include <stdint.h>

#define PLATFORM_SUPPORTS_OTP

/* LN882H register blocks used by the flasher stub. */
#define LN882H_SYSC_CMP_BASE  0x40000000u
#define LN882H_EFUSE_BASE     0x40001800u
#define LN882H_UART0_BASE     0x40002000u
#define LN882H_GPIOA_BASE     0x4000C000u
#define LN882H_SYSC_AWO_BASE  0x40100000u
#define BOOTRAM_BASE          0x20000000u
#define FLASH_BASE            0x10000000u

/* Register offsets touched by the LN882H stub. */
#define LN882H_CMP_DIV_UPDATE 0x00u
#define LN882H_CMP_DIV_PARA   0x04u
#define LN882H_CMP_SW_CLKG    0x10u
#define LN882H_CMP_FUNC_EN    0x1cu
#define LN882H_CMP_FUNC_ISEL0 0x20u
#define LN882H_AWO_DIV_UPDATE 0x00u
#define LN882H_AWO_DIV_PARA   0x04u
#define LN882H_AWO_CLK_SEL    0x10u
#define LN882H_AWO_PMU_REG    0x14u
#define LN882H_AWO_SYSPLL_CTRL 0x70u
#define LN882H_AWO_SLEEP_CFG_HI 0x7cu
#define LN882H_AWO_VSET       0x9cu
#define LN882H_UART_CR1       0x00u
#define LN882H_UART_CR2       0x04u
#define LN882H_UART_BRR       0x0cu
#define LN882H_UART_ISR       0x1cu
#define LN882H_UART_RDR       0x24u
#define LN882H_UART_TDR       0x28u
#define LN882H_GPIOA_DDR      0x18u
#define LN882H_EFUSE_RD_TRIG  0x18u
#define LN882H_EFUSE_STATUS   0x1cu
#define LN882H_EFUSE_SHADOW   0x20u
#define LN882H_EFUSE_CORRECT  0x40u

#define LN882H_UART_ISR_TXE (1u << 7)
#define LN882H_UART_ISR_RXNE (1u << 5)
#define LN882H_UART0_TX_FUNC 2u
#define LN882H_UART0_RX_FUNC 3u

#define REG32(a) (*(volatile uint32_t *)(uintptr_t)(a))

#define AWO_REG(offset) REG32(LN882H_SYSC_AWO_BASE + (offset))
#define CMP_REG(offset) REG32(LN882H_SYSC_CMP_BASE + (offset))
#define UART_REG(offset) REG32(LN882H_UART0_BASE + (offset))
#define EFUSE_REG(offset) REG32(LN882H_EFUSE_BASE + (offset))

static inline void register_field_write(uint32_t address, uint32_t mask, uint32_t value)
{
	uint32_t reg = REG32(address);
	REG32(address) = (reg & ~mask) | (value & mask);
}

static inline void gpioa_direction_input(uint32_t pin)
{
	REG32(LN882H_GPIOA_BASE + LN882H_GPIOA_DDR) &= ~pin;
}

static inline void gpioa_select_uart(uint32_t pin, uint32_t function)
{
	uint32_t shift = (pin == (1u << 2)) ? 16u : 24u;
	uint32_t mask = 0x3fu << shift;
	uint32_t mux = CMP_REG(LN882H_CMP_FUNC_ISEL0);

	CMP_REG(LN882H_CMP_FUNC_ISEL0) = (mux & ~mask) | ((function & 0x3fu) << shift);
}

static inline void gpioa_enable_uart_pin(uint32_t pin)
{
	gpioa_direction_input(pin);
	CMP_REG(LN882H_CMP_FUNC_EN) |= pin;
}

extern uint8_t __StackTop[];

uint16_t crc16_ccitt(const char *buf, int len);
uint32_t ln_crc32_signle_cal(uint8_t *ptr, int len);

#endif
