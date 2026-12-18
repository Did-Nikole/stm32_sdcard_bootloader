/**
 * @file state_store.h
 * @brief Boot state & diagnostic storage abstraction (I2C EEPROM vs. no-EEPROM Flash+BackupRegs).
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef STATE_STORE_H
#define STATE_STORE_H

#include <stdbool.h>
#include <stdint.h>
#include "boot_state.h"

void     state_store_init(void);
void     state_store_deinit(void);
bool     state_store_read(BootState_t *state_out);
bool     state_store_write(BootStateEnum_t state, uint8_t major, uint8_t minor, uint8_t patch);

void     diag_log_code(uint32_t err_code);
uint32_t diag_read_and_clear(void);

#endif /* STATE_STORE_H */
