/**
 * @file state_store.c
 * @brief Boot state & diagnostic backup register storage (I2C EEPROM vs. no-EEPROM).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "state_store.h"
#include "stm32_regs.h"

#if BTL_USE_EEPROM
#include "i2c_eeprom.h"
#endif

static void backup_domain_unlock(void)
{
#ifdef BTL_FAMILY_F1
    RCC->APB1ENR |= RCC_APB1ENR_PWREN | RCC_APB1ENR_BKPEN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_DBP;
#else
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_DBP;
    RCC->BDCR |= RCC_BDCR_RTCEN;
#endif
}

void diag_log_code(uint32_t err_code)
{
    backup_domain_unlock();
#ifdef BTL_FAMILY_F1
    BKP->DR1 = (uint16_t)(err_code & 0xFFFFUL);
    BKP->DR2 = (uint16_t)((err_code >> 16U) & 0xFFFFUL);
#else
    RTC->BKP0R = err_code;
#endif
}

uint32_t diag_read_and_clear(void)
{
    backup_domain_unlock();
#ifdef BTL_FAMILY_F1
    uint32_t val = (uint32_t)(BKP->DR1 & 0xFFFFUL) |
                   ((uint32_t)(BKP->DR2 & 0xFFFFUL) << 16U);
    BKP->DR1 = 0U;
    BKP->DR2 = 0U;
    return val;
#else
    uint32_t val = RTC->BKP0R;
    RTC->BKP0R = BOOT_OK;
    return val;
#endif
}

#if BTL_USE_EEPROM

void state_store_init(void)
{
    eeprom_i2c_init();
}

void state_store_deinit(void)
{
    eeprom_i2c_deinit();
}

bool state_store_read(BootState_t *state_out)
{
    return eeprom_read_boot_state(state_out);
}

bool state_store_write(BootStateEnum_t state, uint8_t major, uint8_t minor, uint8_t patch)
{
    return eeprom_write_boot_state(state, major, minor, patch);
}

#else /* No external EEPROM: use backup register for in-progress flag + Flash .app_header */

#define BKP_STATE_MAGIC 0xA500U

void state_store_init(void)
{
    backup_domain_unlock();
}

void state_store_deinit(void)
{
    /* Nothing to tear down for internal backup registers. */
}

bool state_store_read(BootState_t *state_out)
{
    backup_domain_unlock();
#ifdef BTL_FAMILY_F1
    uint32_t reg = (uint32_t)(BKP->DR3 & 0xFFFFUL) |
                   ((uint32_t)(BKP->DR4 & 0xFFFFUL) << 16U);
#else
    uint32_t reg = RTC->BKP1R;
#endif

    state_out->magic    = BOOT_STATE_MAGIC;
    state_out->state    = ((reg >> 24U) == BOOT_STATE_MAGIC)
                              ? (uint8_t)((reg >> 16U) & 0xFFUL)
                              : (uint8_t)BOOT_STATE_DONE;
    state_out->fw_major = 0U;
    state_out->fw_minor = 0U;
    state_out->fw_patch = 0U;
    state_out->crc8     = 0U;

    /* Read active version directly from Flash .app_header if app vector is valid. */
    uint32_t app_sp = *(__IO uint32_t *)APPLICATION_ADDRESS;
    if ((app_sp >= BTL_RAM_ORIGIN) && (app_sp <= (BTL_RAM_ORIGIN + BTL_RAM_SIZE_BYTES))) {
        const AppHeader_t *hdr = (const AppHeader_t *)APP_HEADER_ADDRESS;
        if (hdr->magic == APP_HEADER_MAGIC) {
            state_out->fw_major = (uint8_t)((hdr->version >> 16U) & 0xFFUL);
            state_out->fw_minor = (uint8_t)((hdr->version >> 8U)  & 0xFFUL);
            state_out->fw_patch = (uint8_t)(hdr->version & 0xFFUL);
        }
    } else {
        /* Corrupt or empty app Flash forces recovery mode. */
        state_out->state = (uint8_t)BOOT_STATE_IN_PROGRESS;
    }
    return true;
}

bool state_store_write(BootStateEnum_t state, uint8_t major, uint8_t minor, uint8_t patch)
{
    (void)major;
    (void)minor;
    (void)patch;
    backup_domain_unlock();
    uint32_t reg = ((uint32_t)BOOT_STATE_MAGIC << 24U) | ((uint32_t)state << 16U);
#ifdef BTL_FAMILY_F1
    BKP->DR3 = (uint16_t)(reg & 0xFFFFUL);
    BKP->DR4 = (uint16_t)((reg >> 16U) & 0xFFFFUL);
#else
    RTC->BKP1R = reg;
#endif
    return true;
}

#endif /* BTL_USE_EEPROM */
