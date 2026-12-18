/**
 * @file gpio_hal.h
 * @brief Family-independent GPIO configuration helpers (STM32F1 CRL/CRH vs F2/F4/F7 MODER/AFR).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef GPIO_HAL_H
#define GPIO_HAL_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32_regs.h"

static inline void gpio_enable_clock(uint32_t port_idx)
{
#ifdef BTL_FAMILY_F1
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | (RCC_APB2ENR_IOPAEN << port_idx);
    (void)RCC->APB2ENR;
#else
    RCC->AHB1ENR |= (1UL << port_idx);
    (void)RCC->AHB1ENR;
#endif
}

static inline void gpio_config_output_pp(GPIO_TypeDef *port, uint32_t pin)
{
#ifdef BTL_FAMILY_F1
    /* MODE = 11 (50 MHz output), CNF = 00 (GP Push-Pull) => 0x3 */
    volatile uint32_t *cr = (pin < 8U) ? &port->CRL : &port->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    *cr = (*cr & ~(0xFUL << shift)) | (0x3UL << shift);
#else
    port->MODER   = (port->MODER   & ~(3UL << (pin * 2U))) | (1UL << (pin * 2U));
    port->OTYPER &= ~(1UL << pin);
    port->OSPEEDR = (port->OSPEEDR & ~(3UL << (pin * 2U))) | (3UL << (pin * 2U));
    port->PUPDR  &= ~(3UL << (pin * 2U));
#endif
}

static inline void gpio_config_input(GPIO_TypeDef *port, uint32_t pin, bool pull_up)
{
#ifdef BTL_FAMILY_F1
    /* MODE = 00 (Input), CNF = 10 (Input with PU/PD) => 0x8; ODR selects PU (1) or PD (0) */
    volatile uint32_t *cr = (pin < 8U) ? &port->CRL : &port->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    *cr = (*cr & ~(0xFUL << shift)) | (0x8UL << shift);
    if (pull_up) {
        port->BSRR = (1UL << pin);
    } else {
        port->BSRR = (1UL << (pin + 16U));
    }
#else
    port->MODER &= ~(3UL << (pin * 2U));
    port->PUPDR  = (port->PUPDR & ~(3UL << (pin * 2U))) |
                   ((pull_up ? 1UL : 2UL) << (pin * 2U));
#endif
}

static inline void gpio_config_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af, bool open_drain)
{
#ifdef BTL_FAMILY_F1
    (void)af;
    /* MODE = 11 (50 MHz), CNF = 10 (AF Push-Pull = 0xB) or 11 (AF Open-Drain = 0xF) */
    volatile uint32_t *cr = (pin < 8U) ? &port->CRL : &port->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    uint32_t cfg = open_drain ? 0xFUL : 0xBUL;
    *cr = (*cr & ~(0xFUL << shift)) | (cfg << shift);
#else
    port->MODER = (port->MODER & ~(3UL << (pin * 2U))) | (2UL << (pin * 2U));
    if (open_drain) {
        port->OTYPER |= (1UL << pin);
    } else {
        port->OTYPER &= ~(1UL << pin);
    }
    port->OSPEEDR = (port->OSPEEDR & ~(3UL << (pin * 2U))) | (3UL << (pin * 2U));
    port->PUPDR   = (port->PUPDR   & ~(3UL << (pin * 2U))) | (1UL << (pin * 2U));
    uint32_t afr_idx = (pin >= 8U) ? 1U : 0U;
    uint32_t shift   = (pin & 7U) * 4U;
    port->AFR[afr_idx] = (port->AFR[afr_idx] & ~(0xFUL << shift)) | ((af & 0xFUL) << shift);
#endif
}

static inline void gpio_deinit_pin(GPIO_TypeDef *port, uint32_t pin)
{
#ifdef BTL_FAMILY_F1
    /* Floating input reset state (MODE=00, CNF=01 => 0x4) */
    volatile uint32_t *cr = (pin < 8U) ? &port->CRL : &port->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    *cr = (*cr & ~(0xFUL << shift)) | (0x4UL << shift);
#else
    port->MODER &= ~(3UL << (pin * 2U));
    port->PUPDR &= ~(3UL << (pin * 2U));
#endif
}

static inline void gpio_set(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = (1UL << pin);
}

static inline void gpio_clear(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = (1UL << (pin + 16U));
}

static inline bool gpio_read(GPIO_TypeDef *port, uint32_t pin)
{
    return ((port->IDR & (1UL << pin)) != 0UL);
}

#endif /* GPIO_HAL_H */
