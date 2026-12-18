# STM32 SD-Card Auto-Updater Bootloader (`stm32_sdcard_bootloader`)

A compact, bare-metal, zero-HAL SD-card bootloader for **STM32F1, STM32F2, STM32F4, and STM32F7** microcontrollers with hardware SDIO / SDMMC.

On boot, the bootloader checks for a lowercase `firmware.upd` file in the root directory of a FAT16/FAT32 microSD card, validates the target `chip_id` and hardware STM32 CRC32 trailer, flashes the application region atomically with SRAM-relocated interrupts, verifies the programmed Flash end-to-end, and hands off cleanly to the application.

## Features

- **Multi-Family STM32 Support**: Built-in support for **STM32F1** (HD/XL), **STM32F2**, **STM32F4**, and **STM32F7** via `tools/mcu_db.py` (easy 1-line additions for other parts).
- **Configurable Status LED**:
  - **`ws2812b` (default on `PB2` / BOOT1)**: DWT cycle-counter bit-banged NeoPixel driver running from `.RamFunc` SRAM — works on **any GPIO pin** (no timer channel needed) and stays live during single-bank Flash erase/program.
  - **`gpio`**: Standard single-color LED (active-high or active-low) driven by TIM6 `.RamFunc` ISR.
  - **`none`**: Zero LED / timer overhead.
- **Configurable SDIO / SDMMC**:
  - **4-bit Quad SDIO** (default) or **1-bit SDIO** mode.
  - **Hardware Card Detect** (`hw`, default on `PC7` active-low) for instant app bypass when no card is seated, or **Software Card Detect** (`sw`) using a fast SD probe timeout with no CD pin required.
- **Configurable EEPROM vs. No-EEPROM**:
  - **`USE_EEPROM=0` (default)**: Zero external I2C hardware required. Uses `.app_header` + internal backup registers for brownout recovery, and renames `firmware.upd` after flashing to lowercase `firmware.bak`, automatically incrementing to `firmware.b01` .. `firmware.b99` on conflict (with FAT `DIR_NTRes = 0x18` lowercase flags).
  - **`USE_EEPROM=1`**: Stores `BootState_t` (state + active version + CRC-8) in an external 24LC16B I2C1 EEPROM and **skips renaming** `firmware.upd` by default.
- **Tiny Bare-Metal Footprint**: Built-in FAT16/FAT32 reader and bare-metal drivers (~5–7 KB Flash, fitting comfortably in the 64 KB bootloader region).

## Quick Start

### Prerequisites

- `arm-none-eabi-gcc` (GNU Arm Embedded Toolchain)
- `make`
- `python3`
- Optional: `st-flash` (`stlink-tools`) or `openocd` for flashing

### Building

```bash
# Default build: STM32F407ZET6, PB2 WS2812B, 4-bit SDIO, HW CD (PC7), no EEPROM
make

# Build for a specific board preset
make BOARD=stm32_som_v33      # PB2 GPIO LED, 24LC16B I2C EEPROM, no rename
make BOARD=default_f103       # STM32F103ZET6 (Cortex-M3, 72 MHz)
make BOARD=default_f207       # STM32F207ZGT6 (Cortex-M3, 120 MHz)
make BOARD=default_f429       # STM32F429ZGT6 (Cortex-M4F, 168 MHz)
make BOARD=default_f746       # STM32F746ZGT6 (Cortex-M7, 168 MHz, SDMMC1)

# Build all board presets
make all-boards

# List all supported MCUs
make list-mcus
```

### Custom Configuration via CLI or `config.mk`

Any option can be overridden on the `make` command line or placed in an untracked `config.mk` file:

```bash
# Example: STM32F429 with WS2812B on PB2, 4-bit SDIO, software card detect, no EEPROM
make MCU=stm32f429zgt6 LED_TYPE=ws2812b LED_PORT=B LED_PIN=2 SD_BUS_WIDTH=4 SD_DETECT_MODE=sw USE_EEPROM=0

# Example: Crystal-less STM32F407 (internal 16 MHz HSI -> 168 MHz SYSCLK, 48 MHz SDIO)
make MCU=stm32f407zet6 CLK_SOURCE=hsi SD_DETECT_MODE=sw

# Example: STM32F207 with 1-bit SDIO, active-low GPIO LED on PA5, 8 MHz crystal
make MCU=stm32f207zgt6 HSE_HZ=8000000 LED_TYPE=gpio LED_PORT=A LED_PIN=5 LED_ACTIVE_LOW=1 SD_BUS_WIDTH=1
```

| Variable | Default | Description |
|---|---|---|
| `MCU` | `stm32f407zet6` | Target MCU from `tools/mcu_db.py` |
| `CLK_SOURCE` | `hse` | `hse` (external crystal) or `hsi` (crystal-less internal RC oscillator: 64 MHz on F1, 120 MHz on F2, 168 MHz on F4/F7) |
| `HSE_HZ` | `0` (MCU default) | External crystal frequency in Hz when `CLK_SOURCE=hse` (PLL auto-calculated) |
| `LED_TYPE` | `ws2812b` | `ws2812b`, `gpio`, or `none` |
| `LED_PORT` / `LED_PIN` | `B` / `2` | GPIO port (`A..I`) and pin (`0..15`) |
| `LED_ACTIVE_LOW` | `0` | `1` for active-low `gpio` LED |
| `WS2812_BRIGHTNESS` | `32` | NeoPixel brightness (`1..255`) |
| `SD_BUS_WIDTH` | `4` | `4` (Quad SDIO) or `1` (1-bit SDIO) |
| `SD_DETECT_MODE` | `hw` | `hw` (GPIO CD pin) or `sw` (probe timeout, no CD pin) |
| `SD_CD_PORT` / `SD_CD_PIN` | `C` / `7` | Hardware Card-Detect GPIO port and pin |
| `SD_CD_ACTIVE_LOW` | `1` | `1` if CD pin pulls LOW when card is inserted |
| `USE_EEPROM` | `0` | `0` = no EEPROM (renames `firmware.upd` to `firmware.bak`/`firmware.b01`..`b99`), `1` = 24LC16B I2C EEPROM (skips rename by default) |
| `EEPROM_I2C_PORT` / `EEPROM_SCL_PIN` / `EEPROM_SDA_PIN` | `B` / `6` / `7` | I2C1 pins when `USE_EEPROM=1` |
| `RENAME_AFTER_UPDATE` | `auto` | `auto` (`1` when `USE_EEPROM=0`, `0` when `USE_EEPROM=1`), or force `0` / `1` |
| `APP_ADDRESS` | `0x08010000` | Application Flash base address (16 KB aligned) |
| `UPD_FILENAME` | `firmware.upd` | Lowercase 8.3 update filename in SD root |

## Packing Application Firmware (`firmware.upd`)

```bash
python3 tools/pack_firmware.py path/to/app.bin firmware.upd 1.2.3 --mcu stm32f407zet6
```

Each `firmware.upd` appends a 12-byte little-endian `UpdateTrailer_t`:
1. `uint32_t chip_id` — Target STM32 `DBGMCU->IDCODE` `DEV_ID` (e.g. `0x0414` F103HD, `0x0411` F207, `0x0413` F407, `0x0419` F429, `0x0449` F746)
2. `uint32_t version` — `(major << 16) | (minor << 8) | patch`
3. `uint32_t crc32` — Exact STM32 hardware CRC32 (`0x04C11DB7`, 32-bit LE words, `0xFF`-padded tail)

## Status LED Patterns

| State | WS2812B Color & Pattern | GPIO LED Pattern |
|---|---|---|
| `PROGRAMMING` | Blue ~0.8 Hz heartbeat | 600 ms ON / 600 ms OFF |
| `RECOVERING` | Amber double-pulse | 150/150/150/900 ms double-pulse |
| `SUCCESS` | Brief solid Green (200 ms) | Brief solid ON (200 ms) |
| `PANIC` | Red N-blinks + 1.5 s dark pause | N-blinks + 1.5 s dark pause |

Panic blink counts: **5** = Flash erase error, **6** = Flash write/verify error, **7** = EEPROM I2C error, **8** = Corrupt/missing app vector table.

## Flashing

```bash
make BOARD=default_f407 flash       # Writes build/default_f407/bootloader.bin @ 0x08000000
make BOARD=default_f407 flash-app   # Writes reference app.bin @ 0x08010000
```

## License & Attribution

Licensed under the **MIT License (Attribution Required)** — see [LICENSE](LICENSE).

- **Company**: [OpenApptNZ.com](https://OpenApptNZ.com)
- **Author**: Nikole
- **Co-Author**: Gemini
