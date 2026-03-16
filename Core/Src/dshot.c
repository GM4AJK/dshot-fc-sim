/*
 * dshot.c — DSHOT300 frame builder and DMA-driven transmitter.
 *
 * Transmission uses TIM1 CH1 in PWM mode. Each timer CC1 event triggers
 * one DMA transfer that writes the next CCR1 value from dshot_dma_buf[].
 * The 17th element is always 0, holding the line low after the last bit.
 *
 * No DMA interrupt is used; dshot_send_frame() polls the DMA TC flag so
 * it does not require changes to stm32g4xx_it.c.
 */

#include "dshot.h"
#include "app.h"
#include "stm32g4xx_hal.h"

/* File-scope DMA buffer (32-bit to match TIM1_CCR1 register width). */
static uint32_t dshot_dma_buf[DSHOT_BUF_LEN];

/* ── dshot_build_frame ───────────────────────────────────────────────────── */
/*
 * Encode one DSHOT frame into dshot_dma_buf[].
 *
 * Frame layout (16 bits, MSB first):
 *   [15:5]  11-bit throttle
 *   [4]     telemetry request bit
 *   [3:0]   CRC = (value ^ value>>4 ^ value>>8) & 0x0F
 *             where value = {throttle[10:0], telemetry}  (12-bit field)
 */
static void dshot_build_frame(uint16_t throttle, uint8_t telemetry)
{
    uint16_t value = (uint16_t)((throttle << 1U) | (telemetry & 1U));
    uint16_t crc   = (value ^ (value >> 4U) ^ (value >> 8U)) & 0x0FU;
    uint16_t frame = (uint16_t)((value << 4U) | crc);

    for (int i = 15; i >= 0; i--)
    {
        dshot_dma_buf[15 - i] = (frame & (1U << (uint16_t)i))
                                 ? DSHOT_CCR_1
                                 : DSHOT_CCR_0;
    }
    dshot_dma_buf[16] = 0U;    /* trailing zero — forces line low */
}

/* ── dshot_init ──────────────────────────────────────────────────────────── */
void dshot_init(void)
{
    /* Timer and DMA already configured by setup_init(). */
    /* Pre-fill buffer with a disarm frame so the first send is valid. */
    dshot_build_frame(0U, 0U);
}

/* ── dshot_send_frame ────────────────────────────────────────────────────── */
/*
 * Send one DSHOT frame. Blocks until the 17-element DMA transfer completes
 * (~57 µs at DSHOT300), then stops the timer.
 */
void dshot_send_frame(uint16_t throttle, uint8_t telemetry)
{
    if (g_dshot_tx_busy)
        return;

    dshot_build_frame(throttle, telemetry);

    g_dshot_tx_busy = 1U;

    /* Arm DMA (Normal mode, no interrupt). Source → TIM1->CCR1. */
    HAL_DMA_Start(&hdma_dshot,
                  (uint32_t)dshot_dma_buf,
                  (uint32_t)&TIM1->CCR1,
                  DSHOT_BUF_LEN);

    /* Enable TIM1 CC1 DMA request and start PWM output. */
    __HAL_TIM_ENABLE_DMA(&htim_dshot, TIM_DMA_CC1);
    HAL_TIM_PWM_Start(&htim_dshot, TIM_CHANNEL_1);

    /* Poll for DMA transfer complete (timeout 2 ms — transfer takes ~57 µs). */
    HAL_DMA_PollForTransfer(&hdma_dshot, HAL_DMA_FULL_TRANSFER, 2U);

    /* Stop PWM output and disable DMA request. */
    HAL_TIM_PWM_Stop(&htim_dshot, TIM_CHANNEL_1);
    __HAL_TIM_DISABLE_DMA(&htim_dshot, TIM_DMA_CC1);

    g_dshot_tx_busy = 0U;
}
