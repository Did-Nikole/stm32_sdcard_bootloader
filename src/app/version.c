/**
 * @file version.c
 * @brief Application version header placed at fixed address APP_HEADER_ADDRESS (.app_header).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "boot_state.h"

#ifndef APP_VERSION_HEX
#define APP_VERSION_HEX 0x00010000UL /* v1.0.0 */
#endif

__attribute__((section(".app_header"), used))
const AppHeader_t g_app_header = {
    .magic    = APP_HEADER_MAGIC,
    .version  = APP_VERSION_HEX,
    .reserved = { 0xFFFFFFFFUL, 0xFFFFFFFFUL }
};
