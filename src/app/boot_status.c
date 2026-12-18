/**
 * @file boot_status.c
 * @brief Application-side helper routines for diagnostic backup registers and optional EEPROM.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "boot_status.h"
#include "state_store.h"

#if BTL_USE_EEPROM
#include "i2c_eeprom.h"
#endif

uint32_t check_bootloader_status(void)
{
    return diag_read_and_clear();
}

bool app_acknowledge_successful_boot(void)
{
    BootState_t st;
    if (!state_store_read(&st)) {
        return false;
    }
    if (st.state == (uint8_t)BOOT_STATE_PENDING) {
        return state_store_write(BOOT_STATE_DONE,
                                 st.fw_major, st.fw_minor, st.fw_patch);
    }
    return true;
}

#if BTL_USE_EEPROM
bool app_write_config_block(uint8_t block_idx, uint8_t offset,
                            const uint8_t *data, uint16_t len)
{
    if ((block_idx < 1U) || (block_idx > 7U) || (data == 0)) {
        return false;
    }
    uint8_t dev_addr = (uint8_t)(BOOT_EEPROM_BLOCK0_ADDR + block_idx);

    while (len > 0U) {
        uint8_t bytes_in_page = (uint8_t)(BOOT_EEPROM_PAGE_SIZE - (offset % BOOT_EEPROM_PAGE_SIZE));
        uint8_t chunk = (len > bytes_in_page) ? bytes_in_page : (uint8_t)len;

        if (!eeprom_write_page_ack_poll(dev_addr, offset, data, chunk)) {
            return false;
        }
        offset = (uint8_t)(offset + chunk);
        data  += chunk;
        len   -= chunk;
    }
    return true;
}

bool app_read_config_block(uint8_t block_idx, uint8_t offset,
                           uint8_t *data_out, uint16_t len)
{
    if ((block_idx < 1U) || (block_idx > 7U) || (data_out == 0) || (len == 0U)) {
        return false;
    }
    uint8_t dev_addr = (uint8_t)(BOOT_EEPROM_BLOCK0_ADDR + block_idx);
    return eeprom_read_bytes(dev_addr, offset, data_out, len);
}
#endif
