# STM32F103ZET6 (High-Density Cortex-M3, 72 MHz, 512 KB Flash, 2 KB pages)
MCU                 ?= stm32f103zet6
HSE_HZ              ?= 8000000
LED_TYPE            ?= ws2812b
LED_PORT            ?= B
LED_PIN             ?= 2
SD_BUS_WIDTH        ?= 4
SD_DETECT_MODE      ?= hw
SD_CD_PORT          ?= C
SD_CD_PIN           ?= 7
USE_EEPROM          ?= 0
RENAME_AFTER_UPDATE ?= auto
