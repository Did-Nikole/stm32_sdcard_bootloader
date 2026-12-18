/**
 * @file flash_ops.c
 * @brief Hardware CRC32, SRAM vector relocation, and F1/F2/F4/F7 internal Flash ops.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "flash_ops.h"
#include "boot_state.h"
#include "stm32_regs.h"

/** @brief 512-byte aligned SRAM vector table used during Flash erase/program. */
static uint32_t g_ram_vector_table[128] __attribute__((aligned(512)));

/* ---- Hardware CRC32 ---- */

void hw_crc_init(void)
{
#ifdef BTL_FAMILY_F1
    RCC->AHBENR |= RCC_AHBENR_CRCEN;
    (void)RCC->AHBENR;
#else
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN;
    (void)RCC->AHB1ENR;
#endif
    CRC->CR = CRC_CR_RESET;
}

void hw_crc_deinit(void)
{
#ifdef BTL_FAMILY_F1
    RCC->AHBENR &= ~RCC_AHBENR_CRCEN;
#else
    RCC->AHB1ENR &= ~RCC_AHB1ENR_CRCEN;
#endif
}

void hw_crc_reset(void)
{
    CRC->CR = CRC_CR_RESET;
}

void hw_crc_update(const uint8_t *data, uint32_t len)
{
    uint32_t i = 0UL;
    while ((i + 4UL) <= len) {
        uint32_t w = (uint32_t)data[i] |
                     ((uint32_t)data[i + 1UL] << 8U) |
                     ((uint32_t)data[i + 2UL] << 16U) |
                     ((uint32_t)data[i + 3UL] << 24U);
        CRC->DR = w;
        i += 4UL;
    }
    if (i < len) {
        uint32_t w = 0xFFFFFFFFUL;
        uint32_t rem = len - i;
        if (rem >= 1UL) w = (w & ~0x000000FFUL) | (uint32_t)data[i];
        if (rem >= 2UL) w = (w & ~0x0000FF00UL) | ((uint32_t)data[i + 1UL] << 8U);
        if (rem >= 3UL) w = (w & ~0x00FF0000UL) | ((uint32_t)data[i + 2UL] << 16U);
        CRC->DR = w;
    }
}

uint32_t hw_crc_value(void)
{
    return CRC->DR;
}

/* ---- SRAM Vector Relocation ---- */

void vectors_relocate_to_ram(void)
{
    const uint32_t *flash_vectors = (const uint32_t *)0x08000000UL;
    uint32_t count = (BTL_VECTOR_COUNT <= 128U) ? BTL_VECTOR_COUNT : 128U;
    for (uint32_t i = 0UL; i < count; i++) {
        g_ram_vector_table[i] = flash_vectors[i];
    }
    cpu_disable_irq();
    SCB->VTOR = ((uint32_t)g_ram_vector_table) & SCB_VTOR_TBLOFF_Msk;
    cpu_dsb();
    cpu_isb();
    cpu_enable_irq();
}

void vectors_restore_to_flash(void)
{
    cpu_disable_irq();
    SCB->VTOR = 0x08000000UL;
    cpu_dsb();
    cpu_isb();
    cpu_enable_irq();
}

/* ---- Internal Flash Erase & Program ---- */

static bool flash_wait_not_busy(void)
{
    while ((FLASH->SR & FLASH_SR_BSY) != 0UL) {
        __asm__ volatile("nop");
    }
    if ((FLASH->SR & FLASH_SR_ERR_MASK) != 0UL) {
        FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;
        return false;
    }
    return true;
}

void flash_unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0UL) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
}

void flash_lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
#ifdef BTL_FAMILY_F7
    FLASH->ACR &= ~FLASH_ACR_ARTEN;
    FLASH->ACR |= FLASH_ACR_ARTRST;
    FLASH->ACR &= ~FLASH_ACR_ARTRST;
    FLASH->ACR |= FLASH_ACR_ARTEN;
#elif !defined(BTL_FAMILY_F1)
    FLASH->ACR &= ~(FLASH_ACR_ICEN | FLASH_ACR_DCEN);
    FLASH->ACR |= (FLASH_ACR_ICRST | FLASH_ACR_DCRST);
    FLASH->ACR &= ~(FLASH_ACR_ICRST | FLASH_ACR_DCRST);
    FLASH->ACR |= (FLASH_ACR_ICEN | FLASH_ACR_DCEN);
#endif
}

bool flash_erase_app_region(void)
{
    FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;
    uint16_t flash_kb = *(__IO uint16_t *)FLASH_SIZE_KB_ADDR;

#if (BTL_FLASH_TYPE == BTL_FLASH_TYPE_F1_PAGE_2K)
    uint32_t phys_end = 0x08000000UL + ((uint32_t)flash_kb * 1024UL);
    uint32_t cfg_end  = APPLICATION_ADDRESS + APPLICATION_MAX_SIZE;
    uint32_t erase_end = (cfg_end < phys_end) ? cfg_end : phys_end;

    for (uint32_t addr = APPLICATION_ADDRESS; addr < erase_end; addr += 2048UL) {
        if (!flash_wait_not_busy()) {
            return false;
        }
        FLASH->CR = FLASH_CR_PER;
        FLASH->AR = addr;
        FLASH->CR |= FLASH_CR_STRT;
        cpu_dsb();
        if (!flash_wait_not_busy()) {
            FLASH->CR &= ~FLASH_CR_PER;
            return false;
        }
        FLASH->CR &= ~FLASH_CR_PER;
    }
    return true;

#else /* F2 / F4 / F7 sector-based Flash */
#if (BTL_FLASH_TYPE == BTL_FLASH_TYPE_F7_SECTOR_32K)
    uint32_t max_sector = (flash_kb >= 2048U) ? 11UL : 7UL;
#else
    uint32_t max_sector = (flash_kb >= 2048U) ? 23UL : ((flash_kb >= 1024U) ? 11UL : 7UL);
#endif
    uint32_t last_sector = (BTL_APP_LAST_SECTOR < max_sector) ? BTL_APP_LAST_SECTOR : max_sector;

    for (uint32_t sector = BTL_APP_FIRST_SECTOR; sector <= last_sector; sector++) {
        if (!flash_wait_not_busy()) {
            return false;
        }
        /* Bank 2 sectors 12..23 on 2 MB F4xx map to SNB[4:0] = 16..27 */
        uint32_t snb = (sector >= 12UL) ? (sector + 4UL) : sector;
        FLASH->CR = FLASH_CR_PSIZE_X32 | FLASH_CR_SER | (snb << FLASH_CR_SNB_SHIFT);
        FLASH->CR |= FLASH_CR_STRT;
        cpu_dsb();
        if (!flash_wait_not_busy()) {
            FLASH->CR &= ~FLASH_CR_SER;
            return false;
        }
        FLASH->CR &= ~FLASH_CR_SER;
    }
    return true;
#endif
}

bool flash_program_buffer(uint32_t dst_addr, const uint8_t *src, uint32_t len)
{
    if ((dst_addr & 3UL) != 0UL) {
        return false;
    }
    FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;

#if (BTL_FLASH_TYPE == BTL_FLASH_TYPE_F1_PAGE_2K)
    /* STM32F1 programs in 16-bit half-words. */
    uint32_t i = 0UL;
    while (i < len) {
        uint16_t hw = 0xFFFFU;
        uint32_t rem = len - i;
        if (rem >= 2UL) {
            hw = (uint16_t)src[i] | ((uint16_t)src[i + 1UL] << 8U);
        } else {
            hw = (uint16_t)src[i] | 0xFF00U;
        }

        if (!flash_wait_not_busy()) {
            return false;
        }
        FLASH->CR = FLASH_CR_PG;
        *(__IO uint16_t *)(dst_addr + i) = hw;
        cpu_dsb();
        if (!flash_wait_not_busy()) {
            FLASH->CR &= ~FLASH_CR_PG;
            return false;
        }
        FLASH->CR &= ~FLASH_CR_PG;

        if (*(__IO uint16_t *)(dst_addr + i) != hw) {
            return false;
        }
        i += 2UL;
    }
    return true;
#else
    /* STM32F2 / F4 / F7 program in 32-bit words (3.3V parallelism). */
    uint32_t i = 0UL;
    while (i < len) {
        uint32_t word = 0xFFFFFFFFUL;
        uint32_t rem = len - i;
        if (rem >= 4UL) {
            word = (uint32_t)src[i] |
                   ((uint32_t)src[i + 1UL] << 8U) |
                   ((uint32_t)src[i + 2UL] << 16U) |
                   ((uint32_t)src[i + 3UL] << 24U);
        } else {
            if (rem >= 1UL) word = (word & ~0x000000FFUL) | (uint32_t)src[i];
            if (rem >= 2UL) word = (word & ~0x0000FF00UL) | ((uint32_t)src[i + 1UL] << 8U);
            if (rem >= 3UL) word = (word & ~0x00FF0000UL) | ((uint32_t)src[i + 2UL] << 16U);
        }

        if (!flash_wait_not_busy()) {
            return false;
        }
        FLASH->CR = FLASH_CR_PSIZE_X32 | FLASH_CR_PG;
        *(__IO uint32_t *)(dst_addr + i) = word;
        cpu_dsb();
        if (!flash_wait_not_busy()) {
            FLASH->CR &= ~FLASH_CR_PG;
            return false;
        }
        FLASH->CR &= ~FLASH_CR_PG;

        if (*(__IO uint32_t *)(dst_addr + i) != word) {
            return false;
        }
        i += 4UL;
    }
    return true;
#endif
}
