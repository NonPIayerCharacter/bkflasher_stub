#include "hal_generic.h"
#include "ln882x_flash_hal.h"

enum
{
	FLASH_WRITE_STATUS = 0x01,
	FLASH_PROGRAM = 0x02,
	FLASH_STATUS1 = 0x05,
	FLASH_WREN = 0x06,
	FLASH_ERASE_SECTOR = 0x20,
	FLASH_STATUS2 = 0x35,
	FLASH_READ_SECURITY = 0x48,
	FLASH_VOLATILE_WREN = 0x50,
	FLASH_ERASE_BLOCK32 = 0x52,
	FLASH_ERASE_CHIP = 0x60,
	FLASH_QUAD_READ = 0x6b,
	FLASH_JEDEC = 0x9f,

	FLASH_BLOCK32_SIZE = 0x8000,
	FLASH_OTP_SIZE = 0x400,
	FLASH_STATUS_BUSY = 1,
	FLASH_STATUS1_UNPROTECTED = 0x03,
	FLASH_STATUS2_CMP = 1u << 6,
	FLASH_STATUS2_QE = 1u << 1
};

static void cache_disable(void)
{
	while(LN_CACHE_CONTROL & LN_CACHE_FILLING) {}
	LN_CACHE_CONTROL &= ~1u;
	LN_SSI_ENABLE = 0;
}

static void cache_enable(void)
{
	LN_SSI_ENABLE = 0;
#if PLATFORM_LN882H
	LN_SSI_DIVIDER = 2;
#else
	LN_SSI_DIVIDER = 4;
#endif
	LN_SSI_SAMPLE = 1;
	LN_SSI_CTRL0 = LN_SSI_QUAD | LN_SSI_FRAME_32 | LN_SSI_RX_ONLY;
	LN_SSI_CTRL1 = 7; // Eight words per cache line.
	LN_SSI_SPI_CONTROL = (8u << 11) | (2u << 8) | (6u << 2);
	LN_SSI_INT_MASK = 0;
	LN_SSI_SELECT = 1;
	LN_SSI_ENABLE = 1;

	LN_CACHE_FLASH = 0;
	LN_CACHE_DATA = LN_SSI_DATA_ADDR;
	LN_CACHE_COMMAND = (2u << 16) | FLASH_QUAD_READ;
	LN_CACHE_CONTROL |= 1;
	LN_CACHE_FLUSH_ALL |= 1;
	LN_CACHE_FLUSH |= 1;
	LN_FLASH_MAP |= 1;
	while(LN_CACHE_FLUSH & 1u) {}
}

static void spi_end(void)
{
	while((LN_SSI_STATUS & LN_SSI_TX_EMPTY) == 0) {}
	while(LN_SSI_STATUS & LN_SSI_BUSY) {}
	LN_SSI_ENABLE = 0;
#if PLATFORM_LN882H
	LN_SSI_DIVIDER = 4;
#endif
}

static void spi_read(const uint8_t* command, uint32_t command_len, uint8_t* data, uint32_t len)
{
#if PLATFORM_LN882H
	LN_SSI_DIVIDER = 16;
#endif
	LN_SSI_SELECT = 0;
	LN_SSI_CTRL0 = LN_SSI_FRAME_8 | LN_SSI_EEPROM_READ;
	LN_SSI_CTRL1 = len - 1;
#if PLATFORM_LN882H
	LN_SSI_SELECT = 1;
#endif
	LN_SSI_ENABLE = 1;

	while(command_len--) LN_SSI_DATA = *command++;
#if PLATFORM_LN8825
	// Queue the command before selecting flash on LN8825.
	LN_SSI_SELECT = 1;
#endif
	while((LN_SSI_STATUS & LN_SSI_TX_EMPTY) == 0) {}
	while(len--)
	{
		while((LN_SSI_STATUS & LN_SSI_RX_READY) == 0) {}
		*data++ = (uint8_t)LN_SSI_DATA;
	}
	spi_end();
}

#if PLATFORM_LN8825
static void spi_write_dma(const uint8_t* data, uint32_t len)
{
	// DMA channel 0, hardware handshake to SSI TX, 8-bit bursts of eight.
	LN_DMA_CFG_LOW = 2u << 5;
	LN_DMA_CFG_HIGH = (1u << 11) | (1u << 2);
	LN_DMA_CTRL_LOW = (1u << 20) | (2u << 14) | (2u << 11) | (2u << 7);
	LN_DMA_MASK_BLOCK = 0x707; // Preserve the controller's existing block-status setup.
	LN_SSI_DMA_TX = 8;
	LN_SSI_DMA = 2;
	LN_SSI_SELECT = 1;
	LN_DMA_SRC = (uintptr_t)data;
	LN_DMA_DST = LN_SSI_DATA_ADDR;
	LN_DMA_COUNT = len;
	LN_DMA_CHANNEL = 0x101; // Enable channel 0 with its write-enable bit.
	while((LN_DMA_BLOCK & 1u) == 0) {}
	LN_DMA_CLEAR_BLOCK = 1;
	LN_SSI_DMA = 0;
}
#endif

static void spi_write(const uint8_t* data, uint32_t len)
{
#if PLATFORM_LN882H
	LN_SSI_DIVIDER = 16;
#endif
	LN_SSI_SELECT = 0;
	LN_SSI_CTRL0 = LN_SSI_FRAME_8 | LN_SSI_TX_ONLY;
	LN_SSI_ENABLE = 1;

#if PLATFORM_LN8825
	// Longer transfers are DMA-fed to prevent a gap within page programming.
	if(len > 16u)
	{
		spi_write_dma(data, len);
	}
	else
	{
		while(len--) LN_SSI_DATA = *data++;
		LN_SSI_SELECT = 1;
	}
#else
	LN_SSI_SELECT = 1;
	while(len--)
	{
		while((LN_SSI_STATUS & LN_SSI_TX_ROOM) == 0) {}
		LN_SSI_DATA = *data++;
	}
#endif
	spi_end();
}

static void spi_command(uint8_t opcode)
{
	spi_write(&opcode, 1);
}

static uint8_t flash_status(uint8_t opcode)
{
	uint8_t value;
	spi_read(&opcode, 1, &value, 1);
	return value;
}

static void flash_wait_ready(void)
{
	while(flash_status(FLASH_STATUS1) & FLASH_STATUS_BUSY) {}
}

static uint32_t flash_read_id(void)
{
	const uint8_t opcode = FLASH_JEDEC;
	uint8_t id[3];
	spi_read(&opcode, 1, id, sizeof(id));
	return ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
}

static void flash_enable_quad(void)
{
	uint8_t sr1 = flash_status(FLASH_STATUS1);
	uint8_t sr2 = flash_status(FLASH_STATUS2);
	const uint8_t status[] = {
		FLASH_WRITE_STATUS,
		sr1 & FLASH_STATUS1_UNPROTECTED,
		(sr2 & ~FLASH_STATUS2_CMP) | FLASH_STATUS2_QE
	};
#if PLATFORM_LN882H
	spi_command(FLASH_VOLATILE_WREN);
#else
	spi_command(FLASH_WREN);
#endif
	spi_write(status, sizeof(status));
	flash_wait_ready();
}

#if PLATFORM_LN882H
static void flash_prepare_th25q16hb(void)
{
	/* The TH25Q16HB requires its existing power-on initialization sequence. */
	const uint8_t enter[] = {0xfa, 0x01, 0x20, 0x0d, 0x03};
	const uint8_t query[] = {FLASH_READ_SECURITY, 0, 0x05, 0x0d, 0};
	spi_command(0x33);
	spi_command(0xcc);
	spi_command(0xaa);
	spi_write(enter, sizeof(enter));

	uint8_t state;
	spi_read(query, sizeof(query), &state, 1);
	if((state & 0x7f) != 0x7c)
	{
		const uint8_t program[] = {0x42, 0, 0x01, 0xfe, 0, 0};
		const uint8_t config_04[] = {0xfa, 0x03, 0x04, 0, 0xfc, 0xfa, 0, 0};
		const uint8_t config_02[] = {0xfa, 0x03, 0x02, 0, 0x79, 0xf3, 0, 0};
		spi_command(FLASH_WREN);
		spi_write(program, sizeof(program));
		flash_wait_ready();
		spi_write(config_04, sizeof(config_04));
		spi_write(config_02, sizeof(config_02));
	}
	spi_command(0x55);
	spi_command(0x88);
}
#endif

void flash_init(void)
{
#if PLATFORM_LN8825
	// Select a pull-down and clear the pull-up on the flash clock pad.
	LN_GPIO_PULLUP &= ~(1u << 16);
	LN_GPIO_PULLDOWN |= 1u << 16;
#endif
	LN_FLASH_PADS |= 1u << 5;
	LN_SSI_SAMPLE = 1;
	LN_SSI_ENABLE = 0;
	LN_SSI_INT_MASK = 0;

#if PLATFORM_LN882H
	LN_SSI_DIVIDER = 2;
	if(flash_read_id() == 0xeb6015u) flash_prepare_th25q16hb();
	uint32_t id = flash_read_id();
	flash_enable_quad();
#else
	LN_SSI_DIVIDER = 4;
	LN_DMA_ENABLE |= 1;
	flash_enable_quad();
	uint32_t id = flash_read_id();
#endif
	flash_id = (id >> 16) | (id & 0xff00u) | ((id & 0xffu) << 16);
	cache_enable();
}

void flash_program_page(uint32_t off, const uint8_t* data)
{
	uint8_t packet[4 + FLASH_PAGE_SIZE] = {FLASH_PROGRAM, off >> 16, off >> 8, off};
	memcpy(packet + 4, data, FLASH_PAGE_SIZE);
	cache_disable();
	spi_command(FLASH_WREN);
	spi_write(packet, sizeof(packet));
	flash_wait_ready();
	cache_enable();
}

int flash_erase_range(uint32_t off, uint32_t len)
{
	if(off % FLASH_SECTOR_SIZE)
		return 0;

	cache_disable();
	// Retain sector erases up to the first block boundary, then use aligned blocks.
	uint32_t first_block = FLASH_BLOCK32_SIZE - (off % FLASH_BLOCK32_SIZE);
	while(len)
	{
		bool block = first_block == 0 && len >= FLASH_BLOCK32_SIZE;
		uint32_t step = block ? FLASH_BLOCK32_SIZE : FLASH_SECTOR_SIZE;
		const uint8_t command[] = {block ? FLASH_ERASE_BLOCK32 : FLASH_ERASE_SECTOR, off >> 16, off >> 8, off};
		spi_command(FLASH_WREN);
		spi_write(command, sizeof(command));
		flash_wait_ready();
		off += step;
		// The host can submit a short final sector. The NOR erases the whole sector.
		len -= MIN(step, len);
		if(first_block) first_block -= step;
	}
	cache_enable();
	return 1;
}

int flash_erase_chip(void)
{
	cache_disable();
	spi_command(FLASH_WREN);
	spi_command(FLASH_ERASE_CHIP);
	flash_wait_ready();
	cache_enable();
	return 1;
}

int read_otp(void)
{
	uint32_t base = 0;
	cache_disable();
#if PLATFORM_LN882H
	// These parts map the first security bank at 0x1000.
	switch(flash_read_id())
	{
		case 0xcd7115u:
		case 0x5e4015u:
		case 0xcd6016u:
			base = 0x1000;
			break;
		default:
			break;
	}
	const uint32_t chunk_size = 256;
#else
	// Keep each LN8825 security read within its sixteen-byte RX FIFO.
	const uint32_t chunk_size = 16;
#endif
	for(uint32_t i = 0; i < FLASH_OTP_SIZE; i += chunk_size)
	{
		uint32_t off = base + i;
		const uint8_t command[] = {FLASH_READ_SECURITY, off >> 16, off >> 8, off, 0};
		spi_read(command, sizeof(command), cmd_buf + i, chunk_size);
	}
	cache_enable();
	return FLASH_OTP_SIZE;
}
