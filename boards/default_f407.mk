# Default Generic STM32F407ZET6 Preset
# PB2 (BOOT1) WS2812B LED, 4-bit Quad SDIO, Hardware CD (PC7), No EEPROM (renames firmware.upd -> firmware.bak/.b01..)
MCU                 ?= stm32f407zet6
HSE_HZ              ?= 0
LED_TYPE            ?= ws2812b
LED_PORT            ?= B
LED_PIN             ?= 2
WS2812_BRIGHTNESS   ?= 32
SD_BUS_WIDTH        ?= 4
SD_DETECT_MODE      ?= hw
SD_CD_PORT          ?= C
SD_CD_PIN           ?= 7
SD_CD_ACTIVE_LOW    ?= 1
USE_EEPROM          ?= 0
RENAME_AFTER_UPDATE ?= auto
