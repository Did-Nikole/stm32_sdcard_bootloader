# Project: STM32 SDCard BootLoader

## Overview
Bare-metal, configurable STM32F1/F2/F4/F7 SD-card (`firmware.upd`) bootloader with FAT16/FAT32, WS2812B/GPIO LED support, 4-bit/1-bit SDIO, hardware/software card detect, and optional I2C EEPROM.

## Architecture & Directory Layout
- `Makefile`: Primary build system (no CMake required)
- `boards/`: Board configuration presets (`*.mk`)
- `tools/`: `mcu_db.py`, `gen_config.py`, `pack_firmware.py`
- `include/`: Unified bare-metal STM32 F1/F2/F4/F7 headers
- `src/`: Bootloader sources (`src/app/` holds the reference application)
- `build/`: Generated build artifacts (gitignored)

## Guidelines & Conventions
- Follow clean, warning-free C11 (`-Wall -Wextra -Werror`) bare-metal practices.
- Always use lowercase filenames (`firmware.upd`, `firmware.bak`, `firmware.b01`..`b99`).
- Run `make all-boards` before committing changes.

## Build & Verification Instructions
```bash
make                       # Build default preset (default_f407)
make BOARD=stm32_som_v33   # Build stm32_som_v3.3 preset
make all-boards            # Build and size-check all MCU family presets
```
## Agent Mantra
- KISS keep it simple stupid.