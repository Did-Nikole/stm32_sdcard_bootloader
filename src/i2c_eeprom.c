/**
 * @file i2c_eeprom.c
 * @brief Bare-metal I2C1 driver for Microchip 24LC16BT-I/OT (F1/F2/F4 I2C v1 & F7 I2C v2).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "i2c_eeprom.h"
#include "clock.h"
#include "gpio_hal.h"
#include "stm32_regs.h"

#if BTL_USE_EEPROM

#define I2C_TIMEOUT_MS         100UL
#define EEPROM_MAX_ACK_POLLS   100U
#define EEPROM_I2C_AF          4U

uint8_t eeprom_crc8(const uint8_t *data, size_t len)
{
    uint8_t crc = 0x00U;
    for (size_t i = 0U; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++) {
            if ((crc & 0x80U) != 0U) {
                crc = (uint8_t)((crc << 1U) ^ 0x07U);
            } else {
                crc <<= 1U;
            }
        }
    }
    return crc;
}

#ifdef BTL_FAMILY_F7 /* ---- STM32F7 I2C v2 ---- */

static bool i2c_wait_isr(uint32_t mask)
{
    uint32_t start = systick_get_ms();
    while ((I2C1->ISR & mask) == 0UL) {
        if ((I2C1->ISR & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO)) != 0UL) {
            return false;
        }
        if ((uint32_t)(systick_get_ms() - start) >= I2C_TIMEOUT_MS) {
            return false;
        }
    }
    return true;
}

void eeprom_i2c_init(void)
{
    gpio_enable_clock(BTL_EEPROM_I2C_PORT_IDX);
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    (void)RCC->APB1ENR;

    gpio_config_af(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SCL_PIN, EEPROM_I2C_AF, true);
    gpio_config_af(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SDA_PIN, EEPROM_I2C_AF, true);

    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;

    /* 400 kHz Fast-Mode @ 42 MHz APB1 I2C1CLK (PRESC=4, SCLL=9, SCLH=3, SDADEL=1, SCLDEL=3) */
    I2C1->CR1     = 0UL;
    I2C1->TIMINGR = 0x40310309UL;
    I2C1->CR1     = I2C_CR1_PE;
}

void eeprom_i2c_deinit(void)
{
    I2C1->CR1 = 0UL;
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;
    RCC->APB1ENR  &= ~RCC_APB1ENR_I2C1EN;
    gpio_deinit_pin(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SCL_PIN);
    gpio_deinit_pin(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SDA_PIN);
}

static bool eeprom_ack_poll(uint8_t block_addr)
{
    for (uint16_t attempt = 0U; attempt < EEPROM_MAX_ACK_POLLS; attempt++) {
        I2C1->ICR = I2C_ICR_ALL;
        I2C1->CR2 = ((uint32_t)(block_addr << 1U)) | I2C_CR2_AUTOEND | I2C_CR2_START;
        uint32_t start = systick_get_ms();
        while ((I2C1->ISR & I2C_ISR_STOPF) == 0UL) {
            if ((uint32_t)(systick_get_ms() - start) >= 5UL) {
                break;
            }
        }
        bool nacked = ((I2C1->ISR & I2C_ISR_NACKF) != 0UL);
        I2C1->ICR = I2C_ICR_ALL;
        if (!nacked) {
            return true;
        }
        systick_delay_ms(1UL);
    }
    return false;
}

bool eeprom_read_bytes(uint8_t block_addr, uint8_t mem_offset, uint8_t *buf, size_t len)
{
    if ((buf == 0) || (len == 0U) || (len > 255U)) {
        return false;
    }
    I2C1->ICR = I2C_ICR_ALL;
    I2C1->CR2 = ((uint32_t)(block_addr << 1U)) | (1UL << 16U) | I2C_CR2_START;
    if (!i2c_wait_isr(I2C_ISR_TXIS)) goto err;
    I2C1->TXDR = mem_offset;
    if (!i2c_wait_isr(I2C_ISR_TC)) goto err;

    I2C1->CR2 = ((uint32_t)(block_addr << 1U)) | I2C_CR2_RD_WRN |
                ((uint32_t)len << 16U) | I2C_CR2_AUTOEND | I2C_CR2_START;
    for (size_t i = 0U; i < len; i++) {
        if (!i2c_wait_isr(I2C_ISR_RXNE)) goto err;
        buf[i] = (uint8_t)I2C1->RXDR;
    }
    (void)i2c_wait_isr(I2C_ISR_STOPF);
    I2C1->ICR = I2C_ICR_ALL;
    return true;
err:
    I2C1->CR2 |= I2C_CR2_STOP;
    I2C1->ICR  = I2C_ICR_ALL;
    return false;
}

bool eeprom_write_page_ack_poll(uint8_t block_addr, uint8_t mem_offset,
                                const uint8_t *data, size_t len)
{
    if ((data == 0) || (len == 0U) || (len > BOOT_EEPROM_PAGE_SIZE)) {
        return false;
    }
    I2C1->ICR = I2C_ICR_ALL;
    I2C1->CR2 = ((uint32_t)(block_addr << 1U)) | ((uint32_t)(len + 1U) << 16U) |
                I2C_CR2_AUTOEND | I2C_CR2_START;
    if (!i2c_wait_isr(I2C_ISR_TXIS)) goto err;
    I2C1->TXDR = mem_offset;
    for (size_t i = 0U; i < len; i++) {
        if (!i2c_wait_isr(I2C_ISR_TXIS)) goto err;
        I2C1->TXDR = data[i];
    }
    if (!i2c_wait_isr(I2C_ISR_STOPF)) goto err;
    I2C1->ICR = I2C_ICR_ALL;
    return eeprom_ack_poll(block_addr);
err:
    I2C1->CR2 |= I2C_CR2_STOP;
    I2C1->ICR  = I2C_ICR_ALL;
    return false;
}

#else /* ---- STM32F1 / F2 / F4 I2C v1 ---- */

static bool i2c_wait_flag_set(volatile uint32_t *reg, uint32_t mask)
{
    uint32_t start = systick_get_ms();
    while ((*reg & mask) == 0UL) {
        if ((I2C1->SR1 & (I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO)) != 0UL) {
            return false;
        }
        if ((uint32_t)(systick_get_ms() - start) >= I2C_TIMEOUT_MS) {
            return false;
        }
    }
    return true;
}

static bool i2c_wait_busy_clear(void)
{
    uint32_t start = systick_get_ms();
    while ((I2C1->SR2 & I2C_SR2_BUSY) != 0UL) {
        if ((uint32_t)(systick_get_ms() - start) >= I2C_TIMEOUT_MS) {
            return false;
        }
    }
    return true;
}

void eeprom_i2c_init(void)
{
    gpio_enable_clock(BTL_EEPROM_I2C_PORT_IDX);
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    (void)RCC->APB1ENR;

    gpio_config_af(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SCL_PIN, EEPROM_I2C_AF, true);
    gpio_config_af(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SDA_PIN, EEPROM_I2C_AF, true);

    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;

    uint32_t apb1_mhz = BTL_APB1_HZ / 1000000UL;
    uint32_t ccr_val  = BTL_APB1_HZ / (3UL * 400000UL);
    if (ccr_val < 1UL) ccr_val = 1UL;
    uint32_t trise    = ((apb1_mhz * 300UL) / 1000UL) + 1UL;

    I2C1->CR2   = apb1_mhz;
    I2C1->CCR   = I2C_CCR_FS | ccr_val;
    I2C1->TRISE = trise;
    I2C1->CR1   = I2C_CR1_PE;
}

void eeprom_i2c_deinit(void)
{
    I2C1->CR1 = 0UL;
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;
    RCC->APB1ENR  &= ~RCC_APB1ENR_I2C1EN;
    gpio_deinit_pin(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SCL_PIN);
    gpio_deinit_pin(BTL_EEPROM_I2C_PORT, BTL_EEPROM_SDA_PIN);
}

static bool eeprom_ack_poll(uint8_t block_addr)
{
    for (uint16_t attempt = 0U; attempt < EEPROM_MAX_ACK_POLLS; attempt++) {
        if (!i2c_wait_busy_clear()) {
            return false;
        }
        I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
        I2C1->CR1 |= I2C_CR1_START;
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) {
            I2C1->CR1 |= I2C_CR1_STOP;
            return false;
        }
        I2C1->DR = (uint32_t)(block_addr << 1U);
        uint32_t start = systick_get_ms();
        while (1) {
            uint32_t sr1 = I2C1->SR1;
            if ((sr1 & I2C_SR1_ADDR) != 0UL) {
                (void)I2C1->SR1;
                (void)I2C1->SR2;
                I2C1->CR1 |= I2C_CR1_STOP;
                return true;
            }
            if ((sr1 & I2C_SR1_AF) != 0UL) {
                I2C1->SR1 &= ~I2C_SR1_AF;
                I2C1->CR1 |= I2C_CR1_STOP;
                break;
            }
            if ((uint32_t)(systick_get_ms() - start) >= 5UL) {
                I2C1->CR1 |= I2C_CR1_STOP;
                break;
            }
        }
        systick_delay_ms(1UL);
    }
    return false;
}

bool eeprom_read_bytes(uint8_t block_addr, uint8_t mem_offset, uint8_t *buf, size_t len)
{
    if ((buf == 0) || (len == 0U) || !i2c_wait_busy_clear()) {
        return false;
    }

    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
    I2C1->CR1 |= I2C_CR1_START;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) goto err;

    I2C1->DR = (uint32_t)(block_addr << 1U);
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_ADDR)) goto err;
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_TXE)) goto err;
    I2C1->DR = mem_offset;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_BTF)) goto err;

    I2C1->CR1 |= I2C_CR1_ACK | I2C_CR1_START;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) goto err;

    I2C1->DR = (uint32_t)((block_addr << 1U) | 1U);
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_ADDR)) goto err;

    if (len == 1U) {
        I2C1->CR1 &= ~I2C_CR1_ACK;
        (void)I2C1->SR1;
        (void)I2C1->SR2;
        I2C1->CR1 |= I2C_CR1_STOP;
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_RXNE)) goto err;
        buf[0] = (uint8_t)I2C1->DR;
        return true;
    }

    (void)I2C1->SR1;
    (void)I2C1->SR2;

    for (size_t i = 0U; i < len; i++) {
        if (i == (len - 1U)) {
            I2C1->CR1 &= ~I2C_CR1_ACK;
            I2C1->CR1 |= I2C_CR1_STOP;
        }
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_RXNE)) goto err;
        buf[i] = (uint8_t)I2C1->DR;
    }
    return true;

err:
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
    return false;
}

bool eeprom_write_page_ack_poll(uint8_t block_addr, uint8_t mem_offset,
                                const uint8_t *data, size_t len)
{
    if ((data == 0) || (len == 0U) || (len > BOOT_EEPROM_PAGE_SIZE)) {
        return false;
    }
    if (!i2c_wait_busy_clear()) {
        return false;
    }

    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
    I2C1->CR1 |= I2C_CR1_START;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) goto err;

    I2C1->DR = (uint32_t)(block_addr << 1U);
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_ADDR)) goto err;
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_TXE)) goto err;
    I2C1->DR = mem_offset;

    for (size_t i = 0U; i < len; i++) {
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_TXE)) goto err;
        I2C1->DR = data[i];
    }

    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_BTF)) goto err;
    I2C1->CR1 |= I2C_CR1_STOP;

    return eeprom_ack_poll(block_addr);

err:
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
    return false;
}

#endif /* BTL_FAMILY_F7 */

bool eeprom_read_boot_state(BootState_t *state_out)
{
    if (!eeprom_read_bytes(BOOT_EEPROM_BLOCK0_ADDR, 0x00U,
                           (uint8_t *)state_out, sizeof(BootState_t))) {
        return false;
    }
    if (state_out->magic != BOOT_STATE_MAGIC) {
        return false;
    }
    return (eeprom_crc8((const uint8_t *)state_out, 5U) == state_out->crc8);
}

bool eeprom_write_boot_state(BootStateEnum_t state,
                             uint8_t major, uint8_t minor, uint8_t patch)
{
    BootState_t rec;
    uint8_t *raw = (uint8_t *)&rec;
    for (size_t i = 0U; i < sizeof(rec); i++) {
        raw[i] = 0xFFU;
    }
    rec.magic    = BOOT_STATE_MAGIC;
    rec.state    = (uint8_t)state;
    rec.fw_major = major;
    rec.fw_minor = minor;
    rec.fw_patch = patch;
    rec.crc8     = eeprom_crc8((const uint8_t *)&rec, 5U);
    return eeprom_write_page_ack_poll(BOOT_EEPROM_BLOCK0_ADDR, 0x00U,
                                      (const uint8_t *)&rec, sizeof(rec));
}

#endif /* BTL_USE_EEPROM */
