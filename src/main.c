/**
 * @file main.c
 * @brief Configurable STM32F1/F2/F4/F7 SD-Card Auto-Updater (firmware.upd) Bootloader.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include <stdbool.h>
#include <stdint.h>

#include "boot_state.h"
#include "clock.h"
#include "fat_fs.h"
#include "flash_ops.h"
#include "led.h"
#include "sdio_sd.h"
#include "state_store.h"
#include "stm32_regs.h"

#define WORK_BUFFER_SIZE 4096UL

static uint8_t g_work_buf[WORK_BUFFER_SIZE] __attribute__((aligned(4)));
static bool    g_sd_initialized = false;

static void system_panic(uint32_t err_code)
{
    diag_log_code(err_code);
    led_set_panic_code((uint8_t)(err_code & 0xFFUL));
    while (1) {
        cpu_wfi();
    }
}

static bool app_vector_is_valid(void)
{
    uint32_t app_sp = *(__IO uint32_t *)APPLICATION_ADDRESS;
    return ((app_sp >= BTL_RAM_ORIGIN) && (app_sp <= (BTL_RAM_ORIGIN + BTL_RAM_SIZE_BYTES)));
}

static void jump_to_application(void)
{
    uint32_t app_sp = *(__IO uint32_t *)APPLICATION_ADDRESS;
    if (!app_vector_is_valid()) {
        system_panic(ERR_CORRUPT_APP);
    }

    led_deinit();
    sd_cd_deinit();
    state_store_deinit();
    if (g_sd_initialized) {
        sd_deinit();
        g_sd_initialized = false;
    }
    hw_crc_deinit();

    SysTick->CTRL = 0UL;
    SysTick->LOAD = 0UL;
    SysTick->VAL  = 0UL;

    cpu_disable_irq();
    for (uint8_t i = 0U; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    system_clock_deinit_to_hsi();

    SCB->VTOR = APPLICATION_ADDRESS;
    cpu_dsb();
    cpu_isb();
    cpu_set_msp(app_sp);

    uint32_t app_entry = *(__IO uint32_t *)(APPLICATION_ADDRESS + 4UL);
    void (*app_reset_handler)(void) = (void (*)(void))app_entry;
    cpu_enable_irq();
    app_reset_handler();

    while (1) {
        cpu_wfi();
    }
}

int main(void)
{
    system_clock_init();
    led_init();
    sd_cd_init();
    hw_crc_init();
    state_store_init();

    /* Step 1: Read persistent BootState_t (I2C EEPROM or Flash .app_header + backup reg). */
    BootState_t current_state;
    bool state_valid = state_store_read(&current_state);
    if (!state_valid) {
        current_state.magic    = BOOT_STATE_MAGIC;
        current_state.state    = (uint8_t)BOOT_STATE_DONE;
        current_state.fw_major = 0U;
        current_state.fw_minor = 0U;
        current_state.fw_patch = 0U;

        if (app_vector_is_valid()) {
            const AppHeader_t *hdr = (const AppHeader_t *)APP_HEADER_ADDRESS;
            if (hdr->magic == APP_HEADER_MAGIC) {
                current_state.fw_major = (uint8_t)((hdr->version >> 16U) & 0xFFUL);
                current_state.fw_minor = (uint8_t)((hdr->version >> 8U)  & 0xFFUL);
                current_state.fw_patch = (uint8_t)(hdr->version & 0xFFUL);
            }
        }
        (void)state_store_write(BOOT_STATE_DONE,
                                current_state.fw_major,
                                current_state.fw_minor,
                                current_state.fw_patch);
    } else if (current_state.state == (uint8_t)BOOT_STATE_IN_PROGRESS) {
        diag_log_code(ERR_RECOVERING);
        led_set_state(LED_STATE_RECOVERING);
    }

    /* Step 2: Card Detect (Hardware GPIO instant bypass, or Software probe in sd_init). */
    if (!sd_is_card_inserted()) {
        diag_log_code(BOOT_OK);
        jump_to_application();
    }

    if (!sd_init()) {
        g_sd_initialized = true;
        diag_log_code(ERR_SD_MOUNT);
        jump_to_application();
    }
    g_sd_initialized = true;

    FatVolume_t vol;
    if (!fat_mount(&vol)) {
        diag_log_code(ERR_SD_MOUNT);
        jump_to_application();
    }

    FatFile_t upd_file;
    if (!fat_open_root_file(&vol, BTL_UPD_NAME11, &upd_file)) {
        diag_log_code(BOOT_OK);
        jump_to_application();
    }

    /* Step 3: Trailer & Hardware CRC32 verification. */
    if ((upd_file.file_size <= (sizeof(UpdateTrailer_t) + 512UL)) ||
        ((upd_file.file_size - sizeof(UpdateTrailer_t)) > APPLICATION_MAX_SIZE)) {
        diag_log_code(ERR_FILE_IO);
        jump_to_application();
    }

    uint32_t payload_size = upd_file.file_size - (uint32_t)sizeof(UpdateTrailer_t);
    UpdateTrailer_t trailer;
    uint32_t br = 0UL;

    if (!fat_seek(&upd_file, payload_size) ||
        !fat_read(&upd_file, (uint8_t *)&trailer, sizeof(UpdateTrailer_t), &br) ||
        (br != sizeof(UpdateTrailer_t))) {
        diag_log_code(ERR_FILE_IO);
        jump_to_application();
    }

    if (trailer.chip_id != EXPECTED_CHIP_ID) {
        diag_log_code(ERR_CHIP_ID);
        jump_to_application();
    }

    if (!fat_seek(&upd_file, 0UL)) {
        diag_log_code(ERR_FILE_IO);
        jump_to_application();
    }
    hw_crc_reset();
    uint32_t remaining = payload_size;
    while (remaining > 0UL) {
        uint32_t chunk = (remaining > WORK_BUFFER_SIZE) ? WORK_BUFFER_SIZE : remaining;
        if (!fat_read(&upd_file, g_work_buf, chunk, &br) || (br != chunk)) {
            diag_log_code(ERR_FILE_IO);
            jump_to_application();
        }
        hw_crc_update(g_work_buf, chunk);
        remaining -= chunk;
    }

    if (hw_crc_value() != trailer.crc32) {
        diag_log_code(ERR_CRC_FAIL);
        jump_to_application();
    }

    /* Step 4: Version gating (relaxed to >= on brownout recovery or missing app). */
    uint8_t req_major = (uint8_t)((trailer.version >> 16U) & 0xFFUL);
    uint8_t req_minor = (uint8_t)((trailer.version >> 8U)  & 0xFFUL);
    uint8_t req_patch = (uint8_t)(trailer.version & 0xFFUL);
    uint32_t current_v = boot_pack_version(current_state.fw_major,
                                           current_state.fw_minor,
                                           current_state.fw_patch);

    bool update_allowed = false;
    if ((current_state.state == (uint8_t)BOOT_STATE_IN_PROGRESS) || !app_vector_is_valid()) {
        update_allowed = (trailer.version >= current_v);
    } else {
        update_allowed = (trailer.version > current_v);
    }

    if (!update_allowed) {
        diag_log_code(BOOT_OK);
        jump_to_application();
    }

    /* Step 5: Flash Erase / Program / Readback Verify. */
    if (current_state.state != (uint8_t)BOOT_STATE_IN_PROGRESS) {
        led_set_state(LED_STATE_PROGRAMMING);
    }
    if (!state_store_write(BOOT_STATE_IN_PROGRESS, req_major, req_minor, req_patch)) {
        system_panic(ERR_EEPROM_IO);
    }

    vectors_relocate_to_ram();
    flash_unlock();

    if (!flash_erase_app_region()) {
        flash_lock();
        vectors_restore_to_flash();
        system_panic(ERR_FLASH_ERASE);
    }

    bool flash_ok = fat_seek(&upd_file, 0UL);
    uint32_t flash_addr = APPLICATION_ADDRESS;
    remaining = payload_size;

    while (flash_ok && (remaining > 0UL)) {
        uint32_t chunk = (remaining > WORK_BUFFER_SIZE) ? WORK_BUFFER_SIZE : remaining;
        if (!fat_read(&upd_file, g_work_buf, chunk, &br) || (br != chunk)) {
            flash_ok = false;
            break;
        }
        if (!flash_program_buffer(flash_addr, g_work_buf, chunk)) {
            flash_ok = false;
            break;
        }
        flash_addr += chunk;
        remaining  -= chunk;
    }

    flash_lock();
    vectors_restore_to_flash();

    if (!flash_ok) {
        system_panic(ERR_FLASH_WRITE);
    }

    /* End-to-end hardware CRC32 verification of programmed internal Flash. */
    hw_crc_reset();
    hw_crc_update((const uint8_t *)APPLICATION_ADDRESS, payload_size);
    if (hw_crc_value() != trailer.crc32) {
        system_panic(ERR_FLASH_WRITE);
    }

    if (!state_store_write(BOOT_STATE_DONE, req_major, req_minor, req_patch)) {
        system_panic(ERR_EEPROM_IO);
    }

#if BTL_RENAME_AFTER_UPDATE
    /* No-EEPROM mode (or forced): rename firmware.upd -> firmware.bak / firmware.b01..b99 */
    (void)fat_rename_to_unique_backup(&upd_file, BTL_BAK_BASE8);
#endif

    led_set_state(LED_STATE_SUCCESS);
    systick_delay_ms(200UL);
    led_set_state(LED_STATE_OFF);

    diag_log_code(BOOT_OK);
    jump_to_application();
    return 0;
}
