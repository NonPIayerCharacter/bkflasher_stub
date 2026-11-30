CROSS_COMPILE ?= arm-none-eabi-

CFLAGS := -mcpu=cortex-m4 -mthumb -flto -Os -std=gnu2x -mthumb -mlittle-endian -fno-strict-aliasing -nostdlib -nostartfiles -ffreestanding -DNO_MINIZ_COMPRESSION -DNO_MINIZ_DECOMPRESSION
LDFLAGS := -mcpu=cortex-m4 -mthumb -flto -Wl,--gc-sections -Wl,-Tplatforms/$(PLATFORM)/stub.ld -Wl,-Map=$(BUILD_DIR)/$(PLATFORM)_stub.map -Wl,--cref -nostdlib -nostartfiles -ffreestanding

SRCS_C += platforms/LN8825/ln8825_hal.c
SRCS_C += platforms/LN882H/ln882x_flash.c

$(FINAL): $(BIN)
	@echo "Producing stub $(FINAL)"
	@gzip -k $(BIN)
	@mv $(BIN).gz $(FINAL)
