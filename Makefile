# Makefile for stm32_sdcard_bootloader (STM32F1 / F2 / F4 / F7)
# Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
# Licensed under the MIT License (Attribution Required).
#
# Quick start:
#   make                                  # Default: STM32F407, PB2 WS2812B, 4-bit SDIO, HW CD, no EEPROM
#   make BOARD=stm32_som_v33              # stm32_som_v3.3 preset (PB2 GPIO LED, 24LC16B EEPROM, no rename)
#   make BOARD=default_f103               # STM32F103ZET6 (Cortex-M3, 72 MHz)
#   make BOARD=default_f207               # STM32F207ZGT6 (Cortex-M3, 120 MHz)
#   make BOARD=default_f429               # STM32F429ZGT6 (Cortex-M4F, 168 MHz)
#   make BOARD=default_f746               # STM32F746ZGT6 (Cortex-M7, 168 MHz)
#   make all-boards                       # Build all presets
#
# CLI overrides (override any board default):
#   make MCU=stm32f429zgt6 LED_TYPE=ws2812b LED_PORT=B LED_PIN=2 SD_DETECT_MODE=sw USE_EEPROM=0

PREFIX      ?= arm-none-eabi-
CC          := $(PREFIX)gcc
OBJCOPY     := $(PREFIX)objcopy
SIZE        := $(PREFIX)size
PYTHON      ?= python3

BOARD       ?= default_f407
VERSION     ?= 1.0.0

# Load optional board preset (command-line vars take precedence over ?= in board files)
BOARD_MK    := boards/$(BOARD).mk
ifneq ($(wildcard $(BOARD_MK)),)
include $(BOARD_MK)
endif

# Optional local user overrides file
ifneq ($(wildcard config.mk),)
include config.mk
endif

# ---- Defaults (PB2 WS2812B, 4-bit Quad SDIO, HW CD on PC7, no EEPROM) ----
MCU                     ?= stm32f407zet6
CLK_SOURCE              ?= hse
HSE_HZ                  ?= 0
LED_TYPE                ?= ws2812b
LED_PORT                ?= B
LED_PIN                 ?= 2
LED_ACTIVE_LOW          ?= 0
WS2812_BRIGHTNESS       ?= 32
SD_BUS_WIDTH            ?= 4
SD_DETECT_MODE          ?= hw
SD_CD_PORT              ?= C
SD_CD_PIN               ?= 7
SD_CD_ACTIVE_LOW        ?= 1
SD_SW_PROBE_TIMEOUT_MS  ?= 80
USE_EEPROM              ?= 0
EEPROM_I2C_PORT         ?= B
EEPROM_SCL_PIN          ?= 6
EEPROM_SDA_PIN          ?= 7
RENAME_AFTER_UPDATE     ?= auto
APP_ADDRESS             ?= 0x08010000
UPD_FILENAME            ?= firmware.upd

BUILD_NAME  ?= $(BOARD)
BUILD_DIR   := build/$(BUILD_NAME)

# Run config generator synchronously during Make parse (fast <30ms) so generated.mk is always fresh
ifeq ($(filter clean all-boards list-mcus,$(MAKECMDGOALS)),)
_GEN_STATUS := $(shell $(PYTHON) tools/gen_config.py \
	--out-dir "$(BUILD_DIR)" \
	--mcu "$(MCU)" \
	--clk-source "$(CLK_SOURCE)" \
	--hse-hz "$(HSE_HZ)" \
	--led-type "$(LED_TYPE)" \
	--led-port "$(LED_PORT)" \
	--led-pin "$(LED_PIN)" \
	--led-active-low "$(LED_ACTIVE_LOW)" \
	--ws2812-brightness "$(WS2812_BRIGHTNESS)" \
	--sd-bus-width "$(SD_BUS_WIDTH)" \
	--sd-detect-mode "$(SD_DETECT_MODE)" \
	--sd-cd-port "$(SD_CD_PORT)" \
	--sd-cd-pin "$(SD_CD_PIN)" \
	--sd-cd-active-low "$(SD_CD_ACTIVE_LOW)" \
	--sd-sw-probe-timeout-ms "$(SD_SW_PROBE_TIMEOUT_MS)" \
	--use-eeprom "$(USE_EEPROM)" \
	--eeprom-i2c-port "$(EEPROM_I2C_PORT)" \
	--eeprom-scl-pin "$(EEPROM_SCL_PIN)" \
	--eeprom-sda-pin "$(EEPROM_SDA_PIN)" \
	--rename-after-update "$(RENAME_AFTER_UPDATE)" \
	--app-address "$(APP_ADDRESS)" \
	--upd-filename "$(UPD_FILENAME)" 1>&2; echo $$?)
ifneq ($(_GEN_STATUS),0)
$(error Configuration generation failed)
endif
include $(BUILD_DIR)/generated.mk
endif

INC_FLAGS   := -I$(BUILD_DIR) -Iinclude
CFLAGS      := $(CPU_FLAGS) -Os -g3 -std=c11 $(INC_FLAGS) \
               -ffunction-sections -fdata-sections -fno-builtin \
               -Wall -Wextra -Werror
LDFLAGS     := $(CPU_FLAGS) -nostartfiles -nostdlib -Wl,--gc-sections

BOOT_LD     := $(BUILD_DIR)/boot.ld
APP_LD      := $(BUILD_DIR)/app.ld

BOOT_SRCS   := src/startup.c src/clock.c src/led.c src/sdio_sd.c \
               src/fat_fs.c src/flash_ops.c src/state_store.c src/main.c
APP_SRCS    := src/startup.c src/clock.c src/state_store.c \
               src/app/boot_status.c src/app/version.c src/app/app_main.c

ifeq ($(GEN_USE_EEPROM),1)
BOOT_SRCS   += src/i2c_eeprom.c
APP_SRCS    += src/i2c_eeprom.c
endif

BOOT_OBJS   := $(patsubst %.c,$(BUILD_DIR)/boot_%.o,$(notdir $(BOOT_SRCS)))
APP_OBJS    := $(patsubst %.c,$(BUILD_DIR)/app_%.o,$(notdir $(APP_SRCS)))

vpath %.c src src/app

BOOT_ELF    := $(BUILD_DIR)/bootloader.elf
BOOT_BIN    := $(BUILD_DIR)/bootloader.bin
BOOT_HEX    := $(BUILD_DIR)/bootloader.hex

APP_ELF     := $(BUILD_DIR)/app.elf
APP_BIN     := $(BUILD_DIR)/app.bin
APP_HEX     := $(BUILD_DIR)/app.hex
APP_UPD     := $(BUILD_DIR)/$(UPD_FILENAME)

ALL_BOARDS  := default_f407 stm32_som_v33 default_f103 default_f207 default_f429 default_f746

.PHONY: all all-boards bootloader app upd size flash flash-app erase list-mcus clean

all: bootloader app upd size

all-boards:
	@for b in $(ALL_BOARDS); do \
		echo "========================================"; \
		echo "Building BOARD=$$b"; \
		echo "========================================"; \
		$(MAKE) --no-print-directory BOARD=$$b all || exit 1; \
	done

bootloader: $(BOOT_BIN) $(BOOT_HEX)

app: $(APP_BIN) $(APP_HEX)

upd: $(APP_UPD)

$(BUILD_DIR)/boot_%.o: %.c $(BUILD_DIR)/boot_config.h $(wildcard include/*.h)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/app_%.o: %.c $(BUILD_DIR)/boot_config.h $(wildcard include/*.h)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BOOT_ELF): $(BOOT_OBJS) $(BOOT_LD)
	$(CC) $(LDFLAGS) -T $(BOOT_LD) -Wl,-Map=$(BUILD_DIR)/bootloader.map $(BOOT_OBJS) -lgcc -o $@

$(BOOT_BIN): $(BOOT_ELF)
	$(OBJCOPY) -O binary $< $@

$(BOOT_HEX): $(BOOT_ELF)
	$(OBJCOPY) -O ihex $< $@

$(APP_ELF): $(APP_OBJS) $(APP_LD)
	$(CC) $(LDFLAGS) -T $(APP_LD) -Wl,-Map=$(BUILD_DIR)/app.map $(APP_OBJS) -lgcc -o $@

$(APP_BIN): $(APP_ELF)
	$(OBJCOPY) -O binary $< $@

$(APP_HEX): $(APP_ELF)
	$(OBJCOPY) -O ihex $< $@

$(APP_UPD): $(APP_BIN) tools/pack_firmware.py
	$(PYTHON) tools/pack_firmware.py $(APP_BIN) $(APP_UPD) $(VERSION) --chip-id $(CHIP_ID_HEX)

size: $(BOOT_ELF) $(APP_ELF)
	@echo "=== [$(BUILD_NAME) / $(MCU)] Bootloader Size ==="
	$(SIZE) $(BOOT_ELF)
	@echo "=== [$(BUILD_NAME) / $(MCU)] Reference App Size (@ $(GEN_APP_ADDRESS)) ==="
	$(SIZE) $(APP_ELF)

flash: $(BOOT_BIN)
	st-flash --reset write $(BOOT_BIN) 0x08000000

flash-app: $(APP_BIN)
	st-flash --reset write $(APP_BIN) $(GEN_APP_ADDRESS)

erase:
	st-flash erase

list-mcus:
	@$(PYTHON) -c "import sys; sys.path.insert(0,'tools'); import mcu_db; print('\n'.join(sorted(mcu_db.MCU_DB.keys())))"

clean:
	rm -rf build
