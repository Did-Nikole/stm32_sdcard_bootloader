#!/usr/bin/env python3
"""
@file mcu_db.py
@brief STM32 MCU database for stm32_sdcard_bootloader (STM32F1 / F2 / F4 / F7).

Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
Licensed under the MIT License (Attribution Required).
"""

from dataclasses import dataclass
from typing import Dict, Optional


@dataclass(frozen=True)
class McuSpec:
    name: str
    family: str            # "F1", "F2", "F4", "F7"
    cpu_flags: str         # GCC -mcpu/-mfpu/-mfloat-abi flags
    has_fpu: bool
    flash_kb: int          # Total internal Flash size in KB
    ram_kb: int            # Main SRAM size in KB
    ram_origin: int        # Main SRAM origin (0x20000000 for F1/F2/F4, 0x20010000/0x20000000 for F7)
    ccm_kb: int            # CCM/DTCM size in KB (0 if none)
    ccm_origin: int
    dev_id: int            # DBGMCU->IDCODE DEV_ID (12-bit)
    default_hse_hz: int
    target_sysclk_hz: int
    flash_ws: int          # Flash wait states at target_sysclk_hz (3.3V)
    apb1_div: int          # APB1 prescaler (1, 2, 4)
    apb2_div: int          # APB2 prescaler (1, 2)
    flash_type: str        # "F1_PAGE_2K", "F24_SECTOR", "F7_SECTOR_32K"
    app_first_sector: int  # First Flash sector index at 0x08010000 (0 for F1 page-based)
    app_last_sector: int   # Last physical sector index (unused on F1)
    vector_count: int      # Total vector table entries (16 core + N IRQs)


MCU_DB: Dict[str, McuSpec] = {
    # ---- STM32F1 High-Density / XL-Density (SDIO-equipped) ----
    "stm32f103ret6": McuSpec(
        name="stm32f103ret6", family="F1",
        cpu_flags="-mcpu=cortex-m3 -mthumb", has_fpu=False,
        flash_kb=512, ram_kb=64, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0414, default_hse_hz=8000000, target_sysclk_hz=72000000,
        flash_ws=2, apb1_div=2, apb2_div=1,
        flash_type="F1_PAGE_2K", app_first_sector=0, app_last_sector=0, vector_count=76,
    ),
    "stm32f103zet6": McuSpec(
        name="stm32f103zet6", family="F1",
        cpu_flags="-mcpu=cortex-m3 -mthumb", has_fpu=False,
        flash_kb=512, ram_kb=64, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0414, default_hse_hz=8000000, target_sysclk_hz=72000000,
        flash_ws=2, apb1_div=2, apb2_div=1,
        flash_type="F1_PAGE_2K", app_first_sector=0, app_last_sector=0, vector_count=76,
    ),
    "stm32f103vgt6": McuSpec(
        name="stm32f103vgt6", family="F1",
        cpu_flags="-mcpu=cortex-m3 -mthumb", has_fpu=False,
        flash_kb=1024, ram_kb=96, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0430, default_hse_hz=8000000, target_sysclk_hz=72000000,
        flash_ws=2, apb1_div=2, apb2_div=1,
        flash_type="F1_PAGE_2K", app_first_sector=0, app_last_sector=0, vector_count=76,
    ),

    # ---- STM32F2 Series ----
    "stm32f205rgt6": McuSpec(
        name="stm32f205rgt6", family="F2",
        cpu_flags="-mcpu=cortex-m3 -mthumb", has_fpu=False,
        flash_kb=1024, ram_kb=128, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0411, default_hse_hz=16000000, target_sysclk_hz=120000000,
        flash_ws=3, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=11, vector_count=98,
    ),
    "stm32f207zet6": McuSpec(
        name="stm32f207zet6", family="F2",
        cpu_flags="-mcpu=cortex-m3 -mthumb", has_fpu=False,
        flash_kb=512, ram_kb=128, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0411, default_hse_hz=16000000, target_sysclk_hz=120000000,
        flash_ws=3, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=7, vector_count=98,
    ),
    "stm32f207zgt6": McuSpec(
        name="stm32f207zgt6", family="F2",
        cpu_flags="-mcpu=cortex-m3 -mthumb", has_fpu=False,
        flash_kb=1024, ram_kb=128, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0411, default_hse_hz=16000000, target_sysclk_hz=120000000,
        flash_ws=3, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=11, vector_count=98,
    ),

    # ---- STM32F4 Series ----
    "stm32f405rgt6": McuSpec(
        name="stm32f405rgt6", family="F4",
        cpu_flags="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=1024, ram_kb=128, ram_origin=0x20000000, ccm_kb=64, ccm_origin=0x10000000,
        dev_id=0x0413, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=11, vector_count=98,
    ),
    "stm32f407zet6": McuSpec(
        name="stm32f407zet6", family="F4",
        cpu_flags="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=512, ram_kb=128, ram_origin=0x20000000, ccm_kb=64, ccm_origin=0x10000000,
        dev_id=0x0413, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=7, vector_count=98,
    ),
    "stm32f407zgt6": McuSpec(
        name="stm32f407zgt6", family="F4",
        cpu_flags="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=1024, ram_kb=128, ram_origin=0x20000000, ccm_kb=64, ccm_origin=0x10000000,
        dev_id=0x0413, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=11, vector_count=98,
    ),
    "stm32f429zgt6": McuSpec(
        name="stm32f429zgt6", family="F4",
        cpu_flags="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=1024, ram_kb=192, ram_origin=0x20000000, ccm_kb=64, ccm_origin=0x10000000,
        dev_id=0x0419, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=11, vector_count=107,
    ),
    "stm32f429zit6": McuSpec(
        name="stm32f429zit6", family="F4",
        cpu_flags="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=2048, ram_kb=192, ram_origin=0x20000000, ccm_kb=64, ccm_origin=0x10000000,
        dev_id=0x0419, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=23, vector_count=107,
    ),
    "stm32f446ret6": McuSpec(
        name="stm32f446ret6", family="F4",
        cpu_flags="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=512, ram_kb=128, ram_origin=0x20000000, ccm_kb=0, ccm_origin=0,
        dev_id=0x0421, default_hse_hz=8000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F24_SECTOR", app_first_sector=4, app_last_sector=7, vector_count=113,
    ),

    # ---- STM32F7 Series (SDMMC1 @ 0x40012C00) ----
    "stm32f746zgt6": McuSpec(
        name="stm32f746zgt6", family="F7",
        cpu_flags="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=1024, ram_kb=256, ram_origin=0x20010000, ccm_kb=64, ccm_origin=0x20000000,
        dev_id=0x0449, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F7_SECTOR_32K", app_first_sector=2, app_last_sector=7, vector_count=114,
    ),
    "stm32f767zit6": McuSpec(
        name="stm32f767zit6", family="F7",
        cpu_flags="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard", has_fpu=True,
        flash_kb=2048, ram_kb=384, ram_origin=0x20020000, ccm_kb=128, ccm_origin=0x20000000,
        dev_id=0x0451, default_hse_hz=16000000, target_sysclk_hz=168000000,
        flash_ws=5, apb1_div=4, apb2_div=2,
        flash_type="F7_SECTOR_32K", app_first_sector=2, app_last_sector=11, vector_count=126,
    ),
}


def get_mcu(name: str) -> McuSpec:
    key = name.strip().lower()
    if key not in MCU_DB:
        known = ", ".join(sorted(MCU_DB.keys()))
        raise ValueError(f"Unsupported MCU '{name}'. Supported MCUs: {known}")
    return MCU_DB[key]


def calc_pll_f247(hse_hz: int, target_sysclk_hz: int) -> tuple:
    """
    Calculate (PLLM, PLLN, PLLP_BITS, PLLQ) for STM32F2/F4/F7 yielding exact
    target_sysclk_hz and exact 48 MHz PLL48CLK (for SDIO/SDMMC).
    VCO_in  = HSE / PLLM  (1..2 MHz recommended)
    VCO_out = VCO_in * PLLN (192..432 MHz)
    SYSCLK  = VCO_out / PLLP (PLLP in {2, 4, 6, 8})
    PLL48   = VCO_out / PLLQ == 48 MHz
    """
    pllp_map = {2: 0, 4: 1, 6: 2, 8: 3}
    for pllp, pllp_bits in pllp_map.items():
        vco_out = target_sysclk_hz * pllp
        if not (192_000_000 <= vco_out <= 432_000_000):
            continue
        if vco_out % 48_000_000 != 0:
            continue
        pllq = vco_out // 48_000_000
        if not (2 <= pllq <= 15):
            continue
        # Prefer VCO_in == 2 MHz, fallback to 1 MHz
        for vco_in in (2_000_000, 1_000_000):
            if hse_hz % vco_in != 0:
                continue
            pllm = hse_hz // vco_in
            if not (2 <= pllm <= 63):
                continue
            if vco_out % vco_in != 0:
                continue
            plln = vco_out // vco_in
            if 50 <= plln <= 432:
                return (pllm, plln, pllp_bits, pllq)
    raise ValueError(
        f"Cannot find exact PLL config for HSE={hse_hz} Hz -> SYSCLK={target_sysclk_hz} Hz + 48 MHz SDIO"
    )


def calc_pll_f1(hse_hz: int, target_sysclk_hz: int) -> tuple:
    """
    Calculate (PLLXTPRE, PLLMUL_VAL) for STM32F1 yielding target_sysclk_hz.
    """
    for xtpre in (0, 1):
        pll_in = hse_hz // (2 if xtpre else 1)
        if target_sysclk_hz % pll_in == 0:
            mul = target_sysclk_hz // pll_in
            if 2 <= mul <= 16:
                return (xtpre, mul)
    raise ValueError(
        f"Cannot find exact F1 PLL config for HSE={hse_hz} Hz -> SYSCLK={target_sysclk_hz} Hz"
    )
