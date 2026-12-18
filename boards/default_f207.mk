# STM32F207ZGT6 (Cortex-M3, 120 MHz, 1024 KB Flash)
MCU                 ?= stm32f207zgt6
HSE_HZ              ?= 16000000
LED_TYPE            ?= ws2812b
LED_PORT            ?= B
LED_PIN             ?= 2
SD_BUS_WIDTH        ?= 4
SD_DETECT_MODE      ?= hw
SD_CD_PORT          ?= C
SD_CD_PIN           ?= 7
USE_EEPROM          ?= 0
RENAME_AFTER_UPDATE ?= auto
