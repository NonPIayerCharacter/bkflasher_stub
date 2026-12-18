#include "../hal_generic.h"

int8_t uart_getc_timeout(uint8_t* out, uint32_t loops)
{
	while(loops--)
	{
		if(UART0->LINE_STATUS & BIT(0))
		{
			*out = UART0->RBR_THR_DLL.RX_BUF & 0xFF;
			return 1;
		}
	}
	return 0;
}

void uart_putc(uint8_t c)
{
	while(!(UART0->LINE_STATUS & BIT(6)));
	UART0->RBR_THR_DLL.TX_HOLD = c;
}

void uart_set_baud(uint32_t baud)
{
	//uint32_t div = baud << 4;
	//div = (HAL_CCM_BusGetAPBSClock() + (div >> 1)) / div;
	//if(div == 0)
	//	div = 1;
	//UART0->LINE_CTRL |= BIT(7);
	//UART0->RBR_THR_DLL.DIV_LOW = div & 0xFF;
	//UART0->DLH_IER.DIV_HIGH = (div >> 8) & 0xFF;
	//UART0->LINE_CTRL &= ~BIT(7);
}

void flash_program_page(uint32_t off, const uint8_t* data)
{

}

int flash_erase_range(uint32_t src, uint32_t len)
{
	return 1;
}

int flash_erase_chip()
{
	return 1;
}

void flash_init(void)
{
	flash_id = 0x00150000u;
}

// use hardware later
int sha256_memory_hardware(uint32_t addr, uint32_t len)
{
	struct sha256_state state = { 0 };
	uint8_t hash[32] = { 0 };
	sha256_init(&state);
	uint32_t remaining = len;
	while(remaining > 0)
	{
		uint32_t chunk = remaining > 0x1000 ? 0x1000 : remaining;
		sha256_process(&state, (void*)addr, chunk);
		addr += chunk;
		remaining -= chunk;
	}
	sha256_done(&state, hash);
	memcpy(cmd_buf, hash, 32);
	return 1;
}

uint8_t get_chip_data(void)
{
	WRITE_REG32(cmd_buf, 0x95C1A37C); // XR806
	return 4;
}

extern int main(void);

__attribute__((section(".Reset_Handler"), used, naked))
void Reset_Handler(void)
{
	__asm volatile("cpsid i");
	extern uint8_t __bss_start__[];
	extern uint8_t __bss_end__[];
	extern uint8_t __StackTop[];
	__asm volatile ("msr msp, %0\n" :: "r" (__StackTop));
	memset((void*)__bss_start__, 0, (__bss_end__ - __bss_start__));
	main();
}
