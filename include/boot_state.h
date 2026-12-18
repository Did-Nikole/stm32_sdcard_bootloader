/**
 * @file boot_state.h
 * @brief Shared bootloader/application ABI: BootState_t, firmware.upd trailer,
 *        AppHeader_t, and diagnostic codes.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef BOOT_STATE_H
#define BOOT_STATE_H

#include <stdint.h>
#include "boot_config.h"

#define APPLICATION_ADDRESS      BTL_APPLICATION_ADDRESS
#define APP_HEADER_ADDRESS       BTL_APP_HEADER_ADDRESS
#define APPLICATION_MAX_SIZE     BTL_APPLICATION_MAX_SIZE
#define EXPECTED_CHIP_ID         BTL_EXPECTED_CHIP_ID

/** @brief Fixed magic byte for BootState_t in EEPROM Block 0 Page 0. */
#define BOOT_STATE_MAGIC         0xA5U
/** @brief Fixed magic word for AppHeader_t ('ADUP'). */
#define APP_HEADER_MAGIC         0x50554441UL

/** @brief 7-bit I2C base address of Microchip 24LC16BT-I/OT Block 0. */
#define BOOT_EEPROM_BLOCK0_ADDR  0x50U
/** @brief 24LC16B physical page write size in bytes. */
#define BOOT_EEPROM_PAGE_SIZE    16U

/** @brief Diagnostic status codes written to backup register (RTC->BKP0R / BKP->DR1..2). */
typedef enum {
    BOOT_OK             = 0x00000000UL, /**< Normal boot / no card inserted */
    ERR_SD_MOUNT        = 0xDEAD0001UL, /**< SD init or FAT mount failed (silent) */
    ERR_FILE_IO         = 0xDEAD0002UL, /**< firmware.upd invalid size or I/O error */
    ERR_CHIP_ID         = 0xDEAD0003UL, /**< Trailer chip_id mismatch */
    ERR_CRC_FAIL        = 0xDEAD0004UL, /**< Hardware CRC32 mismatch */
    ERR_FLASH_ERASE     = 0xDEAD0005UL, /**< Fatal: Flash erase failed (5 blinks) */
    ERR_FLASH_WRITE     = 0xDEAD0006UL, /**< Fatal: Flash program/verify mismatch (6 blinks) */
    ERR_EEPROM_IO       = 0xDEAD0007UL, /**< Fatal: EEPROM I2C/ACK failure (7 blinks) */
    ERR_CORRUPT_APP     = 0xDEAD0008UL, /**< Fatal: Invalid app SP at APPLICATION_ADDRESS (8 blinks) */
    ERR_RECOVERING      = 0xDEAD0009UL  /**< Brownout recovery triggered */
} BootDiagCode_t;

/** @brief Persistent bootloader state values. */
typedef enum {
    BOOT_STATE_DONE        = 0x00U, /**< Stable; normal application execution */
    BOOT_STATE_IN_PROGRESS = 0x01U, /**< Flash erase/write in-flight */
    BOOT_STATE_PENDING     = 0x02U  /**< Newly flashed; awaiting app self-test ACK */
} BootStateEnum_t;

/** @brief 16-byte atomic EEPROM record stored at Block 0 (0x50), offset 0x00. */
typedef struct __attribute__((packed)) {
    uint8_t magic;         /**< Must equal BOOT_STATE_MAGIC (0xA5) */
    uint8_t state;         /**< BootStateEnum_t */
    uint8_t fw_major;      /**< Active firmware major version */
    uint8_t fw_minor;      /**< Active firmware minor version */
    uint8_t fw_patch;      /**< Active firmware patch version */
    uint8_t crc8;          /**< CRC-8 (poly 0x07) over bytes 0..4 */
    uint8_t reserved[10];  /**< Padded with 0xFF to 16-byte page boundary */
} BootState_t;

/** @brief 12-byte trailer appended to the end of firmware.upd. */
typedef struct __attribute__((packed)) {
    uint32_t chip_id;      /**< Must equal EXPECTED_CHIP_ID */
    uint32_t version;      /**< Packed (major << 16) | (minor << 8) | patch */
    uint32_t crc32;        /**< STM32 hardware CRC32 over payload body */
} UpdateTrailer_t;

/** @brief 16-byte application header located at APP_HEADER_ADDRESS (.app_header). */
typedef struct __attribute__((packed)) {
    uint32_t magic;        /**< APP_HEADER_MAGIC ('ADUP') */
    uint32_t version;      /**< Packed (major << 16) | (minor << 8) | patch */
    uint32_t reserved[2];  /**< Reserved (0xFFFFFFFF) */
} AppHeader_t;

static inline uint32_t boot_pack_version(uint8_t major, uint8_t minor, uint8_t patch) {
    return ((uint32_t)major << 16U) | ((uint32_t)minor << 8U) | (uint32_t)patch;
}

#endif /* BOOT_STATE_H */
