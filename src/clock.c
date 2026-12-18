/**
 * @file clock.c
 * @brief Configurable HSE -> SYSCLK / 48 MHz SDIO PLL setup and 1 ms SysTick (F1/F2/F4/F7).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include <stdbool.h>
#include "clock.h"
#include "stm32_regs.h"

#define CLOCK_TIMEOUT_LOOPS 2000000UL

static volatile uint32_t g_systick_ms = 0UL;

void SysTick_Handler(void)
{
    g_systick_ms++;
}

uint32_t systick_get_ms(void)
{
    return g_systick_ms;
}

void systick_delay_ms(uint32_t ms)
{
    uint32_t start = g_systick_ms;
    while ((uint32_t)(g_systick_ms - start) < ms) {
        __asm__ volatile("nop");
    }
}

void system_clock_init(void)
{
    uint32_t loops = 0UL;

#ifdef BTL_FAMILY_F1
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;

#if BTL_USE_HSI
    /* Crystal-less mode: use internal 8 MHz HSI (PLL input = HSI/2 = 4 MHz). */
    RCC->CR |= RCC_CR_HSION;
    while (((RCC->CR & RCC_CR_HSIRDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
        loops++;
    }
    bool osc_ready = ((RCC->CR & RCC_CR_HSIRDY) != 0UL);
#else
    RCC->CR |= RCC_CR_HSEON;
    while (((RCC->CR & RCC_CR_HSERDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
        loops++;
    }
    bool osc_ready = ((RCC->CR & RCC_CR_HSERDY) != 0UL);
#endif

    if (osc_ready) {
        FLASH->ACR = (BTL_FLASH_WS & 0x7UL) | FLASH_ACR_PRFTBE;

        uint32_t cfgr = RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;
#if !BTL_USE_HSI
        cfgr |= RCC_CFGR_PLLSRC_HSE;
        if (BTL_F1_PLLXTPRE != 0UL) {
            cfgr |= RCC_CFGR_PLLXTPRE;
        }
#endif
        cfgr |= ((BTL_F1_PLLMUL - 2UL) & 0xFUL) << RCC_CFGR_PLLMUL_SHIFT;
        RCC->CFGR = cfgr;

        RCC->CR |= RCC_CR_PLLON;
        loops = 0UL;
        while (((RCC->CR & RCC_CR_PLLRDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
            loops++;
        }

        if ((RCC->CR & RCC_CR_PLLRDY) != 0UL) {
            RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_PLL;
            loops = 0UL;
            while (((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_PLL) &&
                   (loops < CLOCK_TIMEOUT_LOOPS)) {
                loops++;
            }
        }
    }
#else /* STM32F2 / STM32F4 / STM32F7 */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
#ifdef BTL_FAMILY_F4
    PWR->CR |= PWR_CR_VOS_F4;
#elif defined(BTL_FAMILY_F7)
    PWR->CR |= PWR_CR_VOS_F7;
#endif

#if BTL_USE_HSI
    /* Crystal-less mode: use internal 16 MHz HSI without touching HSEON (PH0/PH1 stay free). */
    RCC->CR |= RCC_CR_HSION;
    while (((RCC->CR & RCC_CR_HSIRDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
        loops++;
    }
    bool osc_ready = ((RCC->CR & RCC_CR_HSIRDY) != 0UL);
#else
    RCC->CR |= RCC_CR_HSEON;
    while (((RCC->CR & RCC_CR_HSERDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
        loops++;
    }
    bool osc_ready = ((RCC->CR & RCC_CR_HSERDY) != 0UL);
#endif

    if (osc_ready) {
#ifdef BTL_FAMILY_F7
        FLASH->ACR = (BTL_FLASH_WS & 0xFUL) | FLASH_ACR_PRFTEN | FLASH_ACR_ARTEN;
#else
        FLASH->ACR = (BTL_FLASH_WS & 0xFUL) | FLASH_ACR_PRFTEN |
                     FLASH_ACR_ICEN | FLASH_ACR_DCEN;
#endif

        uint32_t ppre1 = (BTL_APB1_DIV == 4UL) ? RCC_CFGR_PPRE1_DIV4 : RCC_CFGR_PPRE1_DIV2;
        uint32_t ppre2 = (BTL_APB2_DIV == 2UL) ? RCC_CFGR_PPRE2_DIV2 : RCC_CFGR_PPRE2_DIV1;
        RCC->CFGR = (RCC->CFGR & ~((0xFUL << 4) | (0x7UL << 10) | (0x7UL << 13))) |
                    ppre1 | ppre2;

        RCC->CR &= ~RCC_CR_PLLON;
        while ((RCC->CR & RCC_CR_PLLRDY) != 0UL) {
            __asm__ volatile("nop");
        }

        RCC->PLLCFGR = (BTL_PLL_M << 0) |
                       (BTL_PLL_N << 6) |
                       (BTL_PLL_P_BITS << 16) |
#if !BTL_USE_HSI
                       RCC_PLLCFGR_PLLSRC_HSE |
#endif
                       (BTL_PLL_Q << 24);

        RCC->CR |= RCC_CR_PLLON;
        loops = 0UL;
        while (((RCC->CR & RCC_CR_PLLRDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
            loops++;
        }

        if ((RCC->CR & RCC_CR_PLLRDY) != 0UL) {
            RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_PLL;
            loops = 0UL;
            while (((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_PLL) &&
                   (loops < CLOCK_TIMEOUT_LOOPS)) {
                loops++;
            }
        }
    }
#endif

    SysTick->CTRL = 0UL;
    SysTick->LOAD = (BTL_SYSCLK_HZ / 1000UL) - 1UL;
    SysTick->VAL  = 0UL;
    SysTick->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;
}

void system_clock_deinit_to_hsi(void)
{
    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0UL) {
        __asm__ volatile("nop");
    }

    RCC->CFGR &= ~RCC_CFGR_SW_MASK;
    while ((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_HSI) {
        __asm__ volatile("nop");
    }

    RCC->CR &= ~(RCC_CR_PLLON | RCC_CR_HSEON);
    RCC->CFGR = 0UL;
    FLASH->ACR = FLASH_ACR_LATENCY_0WS;
}
