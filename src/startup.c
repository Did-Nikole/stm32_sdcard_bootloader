/**
 * @file startup.c
 * @brief Minimal Cortex-M3/M4/M7 vector table and Reset_Handler.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include <stdint.h>
#include "stm32_regs.h"

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern int main(void);

void Reset_Handler(void);
void Default_Handler(void);
void SysTick_Handler(void) __attribute__((weak, alias("Default_Handler")));
void TIM6_DAC_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
void SDIO_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
void DMA2_Stream3_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));

void Default_Handler(void)
{
    while (1) {
        cpu_wfi();
    }
}

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) {
        *dst++ = *src++;
    }

    dst = &_sbss;
    while (dst < &_ebss) {
        *dst++ = 0UL;
    }

#if BTL_HAS_FPU
    /* Enable Cortex-M4/M7 FPU (CP10 and CP11 full access). */
    SCB->CPACR |= (0xFUL << 20);
    cpu_dsb();
    cpu_isb();
#endif

    (void)main();
    while (1) {
        cpu_wfi();
    }
}

__attribute__((section(".isr_vector"), used))
void (*const g_pfnVectors[BTL_VECTOR_COUNT])(void) = {
    (void (*)(void))(&_estack), /*  0: Initial MSP */
    Reset_Handler,              /*  1: Reset */
    Default_Handler,            /*  2: NMI */
    Default_Handler,            /*  3: HardFault */
    Default_Handler,            /*  4: MemManage */
    Default_Handler,            /*  5: BusFault */
    Default_Handler,            /*  6: UsageFault */
    0, 0, 0, 0,                 /*  7..10: Reserved */
    Default_Handler,            /* 11: SVCall */
    Default_Handler,            /* 12: DebugMonitor */
    0,                          /* 13: Reserved */
    Default_Handler,            /* 14: PendSV */
    SysTick_Handler,            /* 15: SysTick */
    [16 ... 64]                 = Default_Handler,
    [16 + SDIO_IRQn]            = SDIO_IRQHandler,         /* 65 */
    [66 ... 69]                 = Default_Handler,
    [16 + TIM6_DAC_IRQn]        = TIM6_DAC_IRQHandler,     /* 70 */
    [71 ... 74]                 = Default_Handler,
    [16 + DMA2_Stream3_IRQn]    = DMA2_Stream3_IRQHandler, /* 75 */
#if (BTL_VECTOR_COUNT > 76)
    [76 ... (BTL_VECTOR_COUNT - 1)] = Default_Handler,
#endif
};
