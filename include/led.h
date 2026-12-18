/**
 * @file led.h
 * @brief Configurable Status LED driver (WS2812B NeoPixel / GPIO / NONE) driven by TIM6 (.RamFunc).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef LED_H
#define LED_H

#include <stdint.h>

typedef enum {
    LED_STATE_OFF = 0,     /**< LED dark / idle */
    LED_STATE_PROGRAMMING, /**< Steady heartbeat (Blue on WS2812B) */
    LED_STATE_RECOVERING,  /**< Double-pulse heartbeat (Amber on WS2812B) */
    LED_STATE_SUCCESS,     /**< Solid brief green flash (WS2812B) / solid ON (GPIO) */
    LED_STATE_PANIC        /**< N diagnostic blinks (Red on WS2812B) + 1500 ms dark pause */
} LedState_t;

void led_init(void);
void led_deinit(void);
void led_set_state(LedState_t state);
void led_set_panic_code(uint8_t blink_count);

#endif /* LED_H */
