#ifndef LN882X_FLASH_HAL_H
#define LN882X_FLASH_HAL_H

/* DesignWare SSI controller shared by both LN parts. */
#define LN_SSI_CTRL0       REG32(0x40200000u)
#define LN_SSI_CTRL1       REG32(0x40200004u)
#define LN_SSI_ENABLE      REG32(0x40200008u)
#define LN_SSI_SELECT      REG32(0x40200010u)
#define LN_SSI_DIVIDER     REG32(0x40200014u)
#define LN_SSI_STATUS      REG32(0x40200028u)
#define LN_SSI_INT_MASK    REG32(0x4020002cu)
#define LN_SSI_DATA_ADDR   0x40200060u
#define LN_SSI_DATA        REG32(LN_SSI_DATA_ADDR)
#define LN_SSI_SAMPLE      REG32(0x402000f0u)
#define LN_SSI_SPI_CONTROL REG32(0x402000f4u)

#define LN_SSI_BUSY        (1u << 0)
#define LN_SSI_TX_ROOM     (1u << 1)
#define LN_SSI_TX_EMPTY    (1u << 2)
#define LN_SSI_RX_READY    (1u << 3)
#define LN_SSI_FRAME_8     (7u << 16)
#define LN_SSI_FRAME_32    (31u << 16)
#define LN_SSI_TX_ONLY     (1u << 8)
#define LN_SSI_RX_ONLY     (2u << 8)
#define LN_SSI_EEPROM_READ (3u << 8)
#define LN_SSI_QUAD        (2u << 21)

#define LN_CACHE_CONTROL   REG32(0x20200000u)
#define LN_CACHE_FLASH     REG32(0x20200004u)
#define LN_CACHE_DATA      REG32(0x20200008u)
#define LN_CACHE_COMMAND   REG32(0x2020000cu)
#define LN_CACHE_FLUSH_ALL REG32(0x20200018u)
#define LN_CACHE_FLUSH     REG32(0x2020001cu)
#define LN_CACHE_FILLING   (1u << 31)

#define LN_FLASH_PADS      REG32(0x40000018u)
#define LN_FLASH_MAP       REG32(0x40100034u)
#if PLATFORM_LN8825
#define LN_GPIO_PULLUP     REG32(0x40100044u)
#define LN_GPIO_PULLDOWN   REG32(0x4010004cu)
#define LN_SSI_DMA         REG32(0x4020004cu)
#define LN_SSI_DMA_TX      REG32(0x40200050u)
#define LN_DMA_SRC         REG32(0x20100000u)
#define LN_DMA_DST         REG32(0x20100008u)
#define LN_DMA_CTRL_LOW    REG32(0x20100018u)
#define LN_DMA_COUNT       REG32(0x2010001cu)
#define LN_DMA_CFG_LOW     REG32(0x20100040u)
#define LN_DMA_CFG_HIGH    REG32(0x20100044u)
#define LN_DMA_BLOCK       REG32(0x201002c8u)
#define LN_DMA_MASK_BLOCK  REG32(0x20100318u)
#define LN_DMA_CLEAR_BLOCK REG32(0x20100340u)
#define LN_DMA_ENABLE      REG32(0x20100398u)
#define LN_DMA_CHANNEL     REG32(0x201003a0u)
#endif

#endif
