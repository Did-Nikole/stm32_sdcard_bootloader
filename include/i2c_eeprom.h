/**
 * @file i2c_eeprom.h
 * @brief Bare-metal I2C1 driver for Microchip 24LC16BT-I/OT (F1/F2/F4 I2C v1 & F7 I2C v2).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef I2C_EEPROM_H
#define I2C_EEPROM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "boot_state.h"

void    eeprom_i2c_init(void);
void    eeprom_i2c_deinit(void);
uint8_t eeprom_crc8(const uint8_t *data, size_t len);
bool    eeprom_read_bytes(uint8_t block_addr, uint8_t mem_offset, uint8_t *buf, size_t len);
bool    eeprom_write_page_ack_poll(uint8_t block_addr, uint8_t mem_offset,
                                   const uint8_t *data, size_t len);
bool    eeprom_read_boot_state(BootState_t *state_out);
bool    eeprom_write_boot_state(BootStateEnum_t state,
                                uint8_t major, uint8_t minor, uint8_t patch);

#endif /* I2C_EEPROM_H */
