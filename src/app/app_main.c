/**
 * @file app_main.c
 * @brief Minimal reference application @ APPLICATION_ADDRESS for testing the bootloader.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "boot_status.h"
#include "clock.h"
#include "gpio_hal.h"
#include "state_store.h"
#include "stm32_regs.h"

volatile uint32_t g_boot_diag = 0UL;

int main(void)
{
    SCB->VTOR = APPLICATION_ADDRESS;
    cpu_dsb();
    cpu_isb();

    system_clock_init();
    g_boot_diag = check_bootloader_status();

    state_store_init();
    (void)app_acknowledge_successful_boot();

#if (BTL_LED_TYPE != BTL_LED_TYPE_NONE)
    gpio_enable_clock(BTL_LED_PORT_IDX);
    gpio_config_output_pp(BTL_LED_PORT, BTL_LED_PIN);
#endif

    while (1) {
#if (BTL_LED_TYPE == BTL_LED_TYPE_GPIO)
        gpio_set(BTL_LED_PORT, BTL_LED_PIN);
        systick_delay_ms(100UL);
        gpio_clear(BTL_LED_PORT, BTL_LED_PIN);
        systick_delay_ms(900UL);
#else
        systick_delay_ms(1000UL);
#endif
    }
}
