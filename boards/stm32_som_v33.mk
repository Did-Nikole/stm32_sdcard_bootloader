# stm32_som_v3.3 Board Preset
# STM32F407ZET6 (or override MCU=stm32f429zgt6), PB2 standard GPIO LED,
# 4-bit Quad SDIO, Hardware CD on PC7, 24LC16B I2C1 EEPROM (PB6/PB7), skips rename by default.
MCU                 ?= stm32f407zet6
HSE_HZ              ?= 16000000
LED_TYPE            ?= gpio
LED_PORT            ?= B
LED_PIN             ?= 2
LED_ACTIVE_LOW      ?= 0
SD_BUS_WIDTH        ?= 4
SD_DETECT_MODE      ?= hw
SD_CD_PORT          ?= C
SD_CD_PIN           ?= 7
SD_CD_ACTIVE_LOW    ?= 1
USE_EEPROM          ?= 1
EEPROM_I2C_PORT     ?= B
EEPROM_SCL_PIN      ?= 6
EEPROM_SDA_PIN      ?= 7
RENAME_AFTER_UPDATE ?= auto
