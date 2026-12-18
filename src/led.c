/**
 * @file led.c
 * @brief Non-blocking TIM6 (150 ms) Status LED controller in SRAM (.RamFunc).
 *        Supports WS2812B (DWT cycle-accurate on ANY GPIO pin), standard GPIO LED, or NONE.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "led.h"
#include "gpio_hal.h"
#include "stm32_regs.h"

#if (BTL_LED_TYPE != BTL_LED_TYPE_NONE)

static volatile LedState_t g_led_state = LED_STATE_OFF;
static volatile uint8_t    g_panic_blink_count = 0U;

#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)

/* Cycle counts derived from BTL_SYSCLK_HZ for WS2812B 800 kHz protocol:
 *   T0H = 350 ns, T1H = 750 ns, T_period = 1250 ns */
#define WS_T0H_CYCLES  ((uint32_t)((BTL_SYSCLK_HZ / 1000000UL) * 35UL / 100UL))
#define WS_T1H_CYCLES  ((uint32_t)((BTL_SYSCLK_HZ / 1000000UL) * 75UL / 100UL))
#define WS_TOT_CYCLES  ((uint32_t)((BTL_SYSCLK_HZ / 1000000UL) * 125UL / 100UL))

/**
 * @brief Transmit a single 24-bit GRB WS2812B frame from SRAM using DWT->CYCCNT.
 */
__attribute__((section(".RamFunc")))
static void ws2812b_send_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t grb = ((uint32_t)g << 16U) | ((uint32_t)r << 8U) | (uint32_t)b;
    uint32_t mask_set = (1UL << BTL_LED_PIN);
    uint32_t mask_clr = (1UL << (BTL_LED_PIN + 16U));

    uint32_t primask = cpu_irq_save();
    for (uint8_t bit = 0U; bit < 24U; bit++) {
        uint32_t t_high = ((grb & 0x00800000UL) != 0UL) ? WS_T1H_CYCLES : WS_T0H_CYCLES;
        uint32_t t0 = DWT->CYCCNT;
        BTL_LED_PORT->BSRR = mask_set;
        while ((uint32_t)(DWT->CYCCNT - t0) < t_high) {
            /* spin */
        }
        BTL_LED_PORT->BSRR = mask_clr;
        while ((uint32_t)(DWT->CYCCNT - t0) < WS_TOT_CYCLES) {
            /* spin */
        }
        grb <<= 1U;
    }
    cpu_irq_restore(primask);
}

#else /* BTL_LED_TYPE_GPIO */

__attribute__((section(".RamFunc")))
static inline void gpio_led_write(bool on)
{
#if BTL_LED_ACTIVE_LOW
    bool level = !on;
#else
    bool level = on;
#endif
    if (level) {
        BTL_LED_PORT->BSRR = (1UL << BTL_LED_PIN);
    } else {
        BTL_LED_PORT->BSRR = (1UL << (BTL_LED_PIN + 16U));
    }
}

#endif /* BTL_LED_TYPE */

void led_init(void)
{
    gpio_enable_clock(BTL_LED_PORT_IDX);
    gpio_config_output_pp(BTL_LED_PORT, BTL_LED_PIN);

#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
    gpio_clear(BTL_LED_PORT, BTL_LED_PIN);
    CoreDebug->DEMCR |= COREDEBUG_DEMCR_TRCENA;
#ifdef BTL_FAMILY_F7
    DWT_LAR = DWT_LAR_UNLOCK_KEY;
#endif
    DWT->CYCCNT = 0UL;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA;
    ws2812b_send_rgb(0U, 0U, 0U);
#else
    gpio_led_write(false);
#endif

    /* Configure TIM6 for 150 ms tick: 10 kHz counter (PSC = clk/10000 - 1, ARR = 1499). */
    RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;
    (void)RCC->APB1ENR;

    TIM6->CR1  = 0UL;
    TIM6->PSC  = (BTL_TIM6_CLK_HZ / 10000UL) - 1UL;
    TIM6->ARR  = 1499UL;
    TIM6->EGR  = TIM_EGR_UG;
    TIM6->SR   = 0UL;
    TIM6->DIER = TIM_DIER_UIE;

    nvic_set_priority(TIM6_DAC_IRQn, 6U);
    nvic_clear_pending_irq(TIM6_DAC_IRQn);
    nvic_enable_irq(TIM6_DAC_IRQn);

    TIM6->CR1 = TIM_CR1_CEN;
}

void led_deinit(void)
{
    TIM6->CR1  = 0UL;
    TIM6->DIER = 0UL;
    nvic_disable_irq(TIM6_DAC_IRQn);
    nvic_clear_pending_irq(TIM6_DAC_IRQn);

    RCC->APB1RSTR |= RCC_APB1RSTR_TIM6RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM6RST;
    RCC->APB1ENR  &= ~RCC_APB1ENR_TIM6EN;

#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
    ws2812b_send_rgb(0U, 0U, 0U);
    DWT->CTRL &= ~DWT_CTRL_CYCCNTENA;
#else
    gpio_led_write(false);
#endif
    gpio_deinit_pin(BTL_LED_PORT, BTL_LED_PIN);
}

void led_set_state(LedState_t state)
{
    g_led_state = state;
}

void led_set_panic_code(uint8_t blink_count)
{
    g_panic_blink_count = blink_count;
    g_led_state = LED_STATE_PANIC;
}

__attribute__((section(".RamFunc")))
void TIM6_DAC_IRQHandler(void)
{
    static uint16_t tick_counter = 0U;

    if ((TIM6->SR & TIM_SR_UIF) != 0UL) {
        TIM6->SR = ~TIM_SR_UIF;
        tick_counter++;

        bool on = false;
#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
        uint8_t r = 0U, g = 0U, b = 0U;
        const uint8_t br = (uint8_t)BTL_WS2812_BRIGHTNESS;
#endif

        switch (g_led_state) {
            case LED_STATE_OFF:
                tick_counter = 0U;
                on = false;
                break;

            case LED_STATE_PROGRAMMING:
                on = ((tick_counter % 8U) < 4U);
#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
                if (on) { b = br; }
#endif
                break;

            case LED_STATE_RECOVERING: {
                uint16_t phase = tick_counter % 9U;
                on = ((phase == 0U) || (phase == 2U));
#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
                if (on) { r = br; g = (uint8_t)(br / 2U); }
#endif
                break;
            }

            case LED_STATE_SUCCESS:
                on = true;
#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
                g = br;
#endif
                break;

            case LED_STATE_PANIC: {
                uint8_t count = g_panic_blink_count;
                if (count == 0U) {
                    count = 1U;
                }
                uint16_t pulse_ticks = (uint16_t)count * 2U;
                uint16_t total_ticks = pulse_ticks + 10U;
                uint16_t phase = tick_counter % total_ticks;
                on = ((phase < pulse_ticks) && ((phase % 2U) == 0U));
#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
                if (on) { r = br; }
#endif
                break;
            }
        }

#if (BTL_LED_TYPE == BTL_LED_TYPE_WS2812B)
        ws2812b_send_rgb(r, g, b);
#else
        gpio_led_write(on);
#endif
    }
}

#else /* BTL_LED_TYPE == BTL_LED_TYPE_NONE */

void led_init(void) {}
void led_deinit(void) {}
void led_set_state(LedState_t state) { (void)state; }
void led_set_panic_code(uint8_t blink_count) { (void)blink_count; }

#endif /* BTL_LED_TYPE */
