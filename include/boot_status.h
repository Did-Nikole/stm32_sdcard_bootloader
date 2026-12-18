/**
 * @file boot_status.h
 * @brief User-application helper API for bootloader diagnostics and optional EEPROM config blocks.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef BOOT_STATUS_H
#define BOOT_STATUS_H

#include <stdbool.h>
#include <stdint.h>
#include "boot_state.h"

uint32_t check_bootloader_status(void);
bool     app_acknowledge_successful_boot(void);

#if BTL_USE_EEPROM
bool app_write_config_block(uint8_t block_idx, uint8_t offset,
                            const uint8_t *data, uint16_t len);
bool app_read_config_block(uint8_t block_idx, uint8_t offset,
                           uint8_t *data_out, uint16_t len);
#endif

#endif /* BOOT_STATUS_H */
