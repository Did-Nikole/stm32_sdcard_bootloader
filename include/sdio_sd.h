/**
 * @file sdio_sd.h
 * @brief Configurable 4-bit / 1-bit SDIO/SDMMC driver with HW or SW Card Detect.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef SDIO_SD_H
#define SDIO_SD_H

#include <stdbool.h>
#include <stdint.h>

#define SD_BLOCK_SIZE 512U

void sd_cd_init(void);
void sd_cd_deinit(void);
bool sd_is_card_inserted(void);

bool sd_init(void);
void sd_deinit(void);
bool sd_read_blocks(uint32_t lba, uint32_t count, uint8_t *buf);
bool sd_write_block(uint32_t lba, const uint8_t *buf);

#endif /* SDIO_SD_H */
