/**
 * @file flash_ops.h
 * @brief Hardware CRC32, SRAM vector relocation, and F1/F2/F4/F7 internal Flash ops.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef FLASH_OPS_H
#define FLASH_OPS_H

#include <stdbool.h>
#include <stdint.h>

void     hw_crc_init(void);
void     hw_crc_deinit(void);
void     hw_crc_reset(void);
void     hw_crc_update(const uint8_t *data, uint32_t len);
uint32_t hw_crc_value(void);

void vectors_relocate_to_ram(void);
void vectors_restore_to_flash(void);

void flash_unlock(void);
void flash_lock(void);
bool flash_erase_app_region(void);
bool flash_program_buffer(uint32_t dst_addr, const uint8_t *src, uint32_t len);

#endif /* FLASH_OPS_H */
