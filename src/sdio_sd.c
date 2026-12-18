/**
 * @file sdio_sd.c
 * @brief Configurable 4-bit / 1-bit SDIO/SDMMC driver with HW or SW Card Detect.
 *        Uses DMA2 Stream 3 Ch4 on STM32F2/F4/F7 and FIFO polling on STM32F1.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#include "sdio_sd.h"
#include "clock.h"
#include "gpio_hal.h"
#include "stm32_regs.h"

#define SD_CMD_TIMEOUT_MS   200UL
#define SD_DATA_TIMEOUT_MS  1000UL
#define SDIO_AF             12U

static uint16_t g_card_rca = 0U;
static bool     g_card_sdhc = false;

/* ---- Card Detect (Hardware GPIO vs Software Probe) ---- */

void sd_cd_init(void)
{
#if BTL_SD_DETECT_HW
    gpio_enable_clock(BTL_SD_CD_PORT_IDX);
    gpio_config_input(BTL_SD_CD_PORT, BTL_SD_CD_PIN, (BTL_SD_CD_ACTIVE_LOW != 0));
#endif
}

void sd_cd_deinit(void)
{
#if BTL_SD_DETECT_HW
    gpio_deinit_pin(BTL_SD_CD_PORT, BTL_SD_CD_PIN);
#endif
}

bool sd_is_card_inserted(void)
{
#if BTL_SD_DETECT_HW
    bool high = gpio_read(BTL_SD_CD_PORT, BTL_SD_CD_PIN);
#if BTL_SD_CD_ACTIVE_LOW
    return !high;
#else
    return high;
#endif
#else
    /* Software detect mode: always attempt SD probe (fast timeout in sd_init). */
    return true;
#endif
}

/* ---- SDIO Command & Transfer Helpers ---- */

static bool sd_send_cmd_timeout(uint8_t cmd_idx, uint32_t arg, uint32_t wait_resp,
                                bool check_crc, uint32_t timeout_ms)
{
    SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
    SDIO->ARG = arg;
    SDIO->CMD = (uint32_t)(cmd_idx & 0x3FU) | wait_resp | SDIO_CMD_CPSMEN;

    uint32_t start = systick_get_ms();
    if (wait_resp == 0UL) {
        while ((SDIO->STA & SDIO_STA_CMDSENT) == 0UL) {
            if ((uint32_t)(systick_get_ms() - start) >= timeout_ms) {
                return false;
            }
        }
        SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
        return true;
    }

    while (1) {
        uint32_t sta = SDIO->STA;
        if ((sta & SDIO_STA_CTIMEOUT) != 0UL) {
            SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
            return false;
        }
        if ((sta & SDIO_STA_CCRCFAIL) != 0UL) {
            SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
            return !check_crc;
        }
        if ((sta & SDIO_STA_CMDREND) != 0UL) {
            SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
            return true;
        }
        if ((uint32_t)(systick_get_ms() - start) >= timeout_ms) {
            return false;
        }
    }
}

static bool sd_send_cmd(uint8_t cmd_idx, uint32_t arg, uint32_t wait_resp, bool check_crc)
{
    return sd_send_cmd_timeout(cmd_idx, arg, wait_resp, check_crc, SD_CMD_TIMEOUT_MS);
}

static bool sd_wait_transfer_state(void)
{
    uint32_t start = systick_get_ms();
    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        if (sd_send_cmd(13U, (uint32_t)g_card_rca << 16U, SDIO_CMD_WAITRESP_SHORT, true)) {
            uint32_t state = (SDIO->RESP1 >> 9U) & 0x0FUL;
            if (state == 4UL) {
                return true;
            }
        }
        systick_delay_ms(1UL);
    }
    return false;
}

bool sd_init(void)
{
    g_card_rca  = 0U;
    g_card_sdhc = false;

    /* Enable GPIOC (port 2) and GPIOD (port 3) clocks. */
    gpio_enable_clock(2U);
    gpio_enable_clock(3U);

#ifdef BTL_FAMILY_F1
    RCC->AHBENR |= RCC_AHBENR_SDIOEN;
    (void)RCC->AHBENR;
#else
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_SDIOEN;
    (void)RCC->APB2ENR;
#endif

    /* PC8 (D0), PC12 (CK), PD2 (CMD) always configured; PC9..PC11 (D1..D3) in 4-bit mode. */
    gpio_config_af(GPIOC, 8U,  SDIO_AF, false);
#if (BTL_SD_BUS_WIDTH == 4U)
    gpio_config_af(GPIOC, 9U,  SDIO_AF, false);
    gpio_config_af(GPIOC, 10U, SDIO_AF, false);
    gpio_config_af(GPIOC, 11U, SDIO_AF, false);
#endif
    gpio_config_af(GPIOC, 12U, SDIO_AF, false);
    gpio_config_af(GPIOD, 2U,  SDIO_AF, false);

#ifndef BTL_FAMILY_F1
    RCC->APB2RSTR |= RCC_APB2RSTR_SDIORST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SDIORST;
#endif

    /* Init clock <= 400 kHz:
     *   F1: SDIOCLK = HCLK (72 MHz) -> div 178 => 72 / 180 = 400 kHz
     *   F2/F4/F7: SDIOCLK = PLL48 (48 MHz) -> div 118 => 48 / 120 = 400 kHz */
#ifdef BTL_FAMILY_F1
    uint32_t init_div = 178UL;
    uint32_t xfer_div = 1UL; /* 72 MHz / (1 + 2) = 24 MHz */
#else
    uint32_t init_div = 118UL;
    uint32_t xfer_div = 0UL; /* 48 MHz / (0 + 2) = 24 MHz */
#endif

    SDIO->POWER = SDIO_POWER_PWRCTRL_ON;
    SDIO->CLKCR = init_div | SDIO_CLKCR_CLKEN;
    systick_delay_ms(2UL);

    uint32_t probe_timeout = (BTL_SD_DETECT_HW != 0) ? SD_CMD_TIMEOUT_MS : BTL_SD_SW_PROBE_MS;

    /* CMD0: GO_IDLE_STATE */
    if (!sd_send_cmd_timeout(0U, 0UL, 0UL, false, probe_timeout)) {
        return false;
    }

    /* CMD8: SEND_IF_COND (2.7-3.6V, check pattern 0xAA) */
    bool v2_card = false;
    if (sd_send_cmd_timeout(8U, 0x000001AAUL, SDIO_CMD_WAITRESP_SHORT, true, probe_timeout)) {
        if ((SDIO->RESP1 & 0xFFUL) == 0xAAUL) {
            v2_card = true;
        }
    }

    /* ACMD41: SD_SEND_OP_COND until card ready (bit 31 set). */
    uint32_t acmd_limit = (BTL_SD_DETECT_HW != 0) ? 1000UL : (BTL_SD_SW_PROBE_MS * 4UL);
    uint32_t start = systick_get_ms();
    uint32_t ocr = 0UL;
    while (1) {
        if (!sd_send_cmd_timeout(55U, 0UL, SDIO_CMD_WAITRESP_SHORT, true, probe_timeout)) {
            return false;
        }
        uint32_t acmd41_arg = 0x80100000UL | (v2_card ? 0x40000000UL : 0UL);
        if (!sd_send_cmd_timeout(41U, acmd41_arg, SDIO_CMD_WAITRESP_SHORT, false, probe_timeout)) {
            return false;
        }
        ocr = SDIO->RESP1;
        if ((ocr & 0x80000000UL) != 0UL) {
            break;
        }
        if ((uint32_t)(systick_get_ms() - start) >= acmd_limit) {
            return false;
        }
        systick_delay_ms(5UL);
    }
    g_card_sdhc = ((ocr & 0x40000000UL) != 0UL);

    /* CMD2: ALL_SEND_CID */
    if (!sd_send_cmd(2U, 0UL, SDIO_CMD_WAITRESP_LONG, false)) return false;

    /* CMD3: SEND_RELATIVE_ADDR */
    if (!sd_send_cmd(3U, 0UL, SDIO_CMD_WAITRESP_SHORT, true)) return false;
    g_card_rca = (uint16_t)(SDIO->RESP1 >> 16U);

    /* CMD7: SELECT_CARD */
    if (!sd_send_cmd(7U, (uint32_t)g_card_rca << 16U, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }

    /* CMD16: SET_BLOCKLEN = 512 bytes (for SDSC) */
    if (!g_card_sdhc) {
        if (!sd_send_cmd(16U, SD_BLOCK_SIZE, SDIO_CMD_WAITRESP_SHORT, true)) {
            return false;
        }
    }

#if (BTL_SD_BUS_WIDTH == 4U)
    /* Switch to 4-bit wide bus via ACMD6 (arg = 2). */
    if (!sd_send_cmd(55U, (uint32_t)g_card_rca << 16U, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }
    if (!sd_send_cmd(6U, 2UL, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }
    SDIO->CLKCR = xfer_div | SDIO_CLKCR_CLKEN | SDIO_CLKCR_WIDBUS_4B;
#else
    SDIO->CLKCR = xfer_div | SDIO_CLKCR_CLKEN;
#endif

    return true;
}

void sd_deinit(void)
{
#ifndef BTL_FAMILY_F1
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    while ((DMA2_Stream3->CR & DMA_SxCR_EN) != 0UL) {
        __asm__ volatile("nop");
    }
    DMA2->LIFCR = DMA_LIFCR_STREAM3_ALL;
#endif

    SDIO->DCTRL = 0UL;
    SDIO->CLKCR = 0UL;
    SDIO->POWER = 0UL;

#ifdef BTL_FAMILY_F1
    RCC->AHBENR &= ~RCC_AHBENR_SDIOEN;
#else
    RCC->APB2RSTR |= RCC_APB2RSTR_SDIORST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SDIORST;
    RCC->APB2ENR  &= ~RCC_APB2ENR_SDIOEN;
    RCC->AHB1ENR  &= ~RCC_AHB1ENR_DMA2EN;
#endif

    gpio_deinit_pin(GPIOC, 8U);
#if (BTL_SD_BUS_WIDTH == 4U)
    gpio_deinit_pin(GPIOC, 9U);
    gpio_deinit_pin(GPIOC, 10U);
    gpio_deinit_pin(GPIOC, 11U);
#endif
    gpio_deinit_pin(GPIOC, 12U);
    gpio_deinit_pin(GPIOD, 2U);
}

bool sd_read_blocks(uint32_t lba, uint32_t count, uint8_t *buf)
{
    if ((count == 0UL) || (buf == 0) || (((uint32_t)buf & 3UL) != 0UL)) {
        return false;
    }
    if (!sd_wait_transfer_state()) {
        return false;
    }

    uint32_t total_bytes = count * SD_BLOCK_SIZE;
    uint32_t addr = g_card_sdhc ? lba : (lba * SD_BLOCK_SIZE);

#ifdef BTL_FAMILY_F1
    /* STM32F1: polled 32-bit FIFO read (zero DMA channel conflicts, fast at 72 MHz). */
    SDIO->DCTRL  = 0UL;
    SDIO->ICR    = SDIO_ICR_STATIC_FLAGS;
    SDIO->DTIMER = 0xFFFFFFFFUL;
    SDIO->DLEN   = total_bytes;
    SDIO->DCTRL  = SDIO_DCTRL_DBLOCKSIZE_512 | SDIO_DCTRL_DTDIR_READ | SDIO_DCTRL_DTEN;

    uint8_t cmd = (count > 1UL) ? 18U : 17U;
    if (!sd_send_cmd(cmd, addr, SDIO_CMD_WAITRESP_SHORT, true)) {
        SDIO->DCTRL = 0UL;
        return false;
    }

    uint32_t *words = (uint32_t *)buf;
    uint32_t total_words = total_bytes / 4UL;
    uint32_t read_words = 0UL;
    uint32_t start = systick_get_ms();
    bool ok = false;

    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        uint32_t sta = SDIO->STA;
        if ((sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT |
                    SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) != 0UL) {
            break;
        }
        while (((SDIO->STA & SDIO_STA_RXDAVL) != 0UL) && (read_words < total_words)) {
            words[read_words++] = SDIO->FIFO;
        }
        if ((read_words >= total_words) && ((SDIO->STA & SDIO_STA_DATAEND) != 0UL)) {
            ok = true;
            break;
        }
    }

    if (count > 1UL) {
        (void)sd_send_cmd(12U, 0UL, SDIO_CMD_WAITRESP_SHORT, true);
    }
    SDIO->DCTRL = 0UL;
    SDIO->ICR   = SDIO_ICR_STATIC_FLAGS;
    return ok;

#else /* STM32F2 / STM32F4 / STM32F7: DMA2 Stream 3 Ch4 */
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    while ((DMA2_Stream3->CR & DMA_SxCR_EN) != 0UL) {
        __asm__ volatile("nop");
    }
    DMA2->LIFCR = DMA_LIFCR_STREAM3_ALL;
    DMA2_Stream3->PAR  = (uint32_t)&SDIO->FIFO;
    DMA2_Stream3->M0AR = (uint32_t)buf;
    DMA2_Stream3->NDTR = total_bytes / 4UL;
    DMA2_Stream3->FCR  = DMA_SxFCR_DMDIS | DMA_SxFCR_FTH_FULL;
    DMA2_Stream3->CR   = DMA_SxCR_CHSEL_4 | DMA_SxCR_MBURST_INCR4 | DMA_SxCR_PBURST_INCR4 |
                         DMA_SxCR_PL_VHIGH | DMA_SxCR_MSIZE_WORD | DMA_SxCR_PSIZE_WORD |
                         DMA_SxCR_MINC | DMA_SxCR_DIR_P2M | DMA_SxCR_PFCTRL;
    DMA2_Stream3->CR |= DMA_SxCR_EN;

    SDIO->DCTRL  = 0UL;
    SDIO->ICR    = SDIO_ICR_STATIC_FLAGS;
    SDIO->DTIMER = 0xFFFFFFFFUL;
    SDIO->DLEN   = total_bytes;
    SDIO->DCTRL  = SDIO_DCTRL_DBLOCKSIZE_512 | SDIO_DCTRL_DMAEN |
                   SDIO_DCTRL_DTDIR_READ | SDIO_DCTRL_DTEN;

    uint8_t cmd = (count > 1UL) ? 18U : 17U;
    if (!sd_send_cmd(cmd, addr, SDIO_CMD_WAITRESP_SHORT, true)) {
        DMA2_Stream3->CR &= ~DMA_SxCR_EN;
        SDIO->DCTRL = 0UL;
        return false;
    }

    uint32_t start = systick_get_ms();
    bool ok = false;
    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        uint32_t sta = SDIO->STA;
        if ((sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT |
                    SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) != 0UL) {
            break;
        }
        if (((sta & SDIO_STA_DATAEND) != 0UL) && ((DMA2->LISR & DMA_LISR_TCIF3) != 0UL)) {
            ok = true;
            break;
        }
    }

    if (count > 1UL) {
        (void)sd_send_cmd(12U, 0UL, SDIO_CMD_WAITRESP_SHORT, true);
    }

    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    SDIO->DCTRL = 0UL;
    SDIO->ICR   = SDIO_ICR_STATIC_FLAGS;
    return ok;
#endif
}

bool sd_write_block(uint32_t lba, const uint8_t *buf)
{
    if ((buf == 0) || (((uint32_t)buf & 3UL) != 0UL)) {
        return false;
    }
    if (!sd_wait_transfer_state()) {
        return false;
    }

    uint32_t addr = g_card_sdhc ? lba : (lba * SD_BLOCK_SIZE);

    SDIO->DCTRL  = 0UL;
    SDIO->ICR    = SDIO_ICR_STATIC_FLAGS;
    SDIO->DTIMER = 0xFFFFFFFFUL;
    SDIO->DLEN   = SD_BLOCK_SIZE;

    if (!sd_send_cmd(24U, addr, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }

    SDIO->DCTRL = SDIO_DCTRL_DBLOCKSIZE_512 | SDIO_DCTRL_DTEN;

    const uint32_t *words = (const uint32_t *)buf;
    uint32_t written = 0UL;
    uint32_t start = systick_get_ms();
    bool ok = false;

    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        uint32_t sta = SDIO->STA;
        if ((sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT |
                    SDIO_STA_TXUNDERR | SDIO_STA_STBITERR)) != 0UL) {
            break;
        }
        if ((written < 128UL) && ((sta & SDIO_STA_TXFIFOHE) != 0UL)) {
            for (uint32_t k = 0UL; (k < 8UL) && (written < 128UL); k++) {
                SDIO->FIFO = words[written++];
            }
        }
        if ((sta & SDIO_STA_DATAEND) != 0UL) {
            ok = true;
            break;
        }
    }

    SDIO->DCTRL = 0UL;
    SDIO->ICR   = SDIO_ICR_STATIC_FLAGS;
    if (!ok) {
        return false;
    }
    return sd_wait_transfer_state();
}
