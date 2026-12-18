/**
 * @file clock.h
 * @brief Configurable system clock setup and 1 ms SysTick timer.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

void     system_clock_init(void);
void     system_clock_deinit_to_hsi(void);
uint32_t systick_get_ms(void);
void     systick_delay_ms(uint32_t ms);

#endif /* CLOCK_H */
