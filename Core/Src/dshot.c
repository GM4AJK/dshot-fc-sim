/*
 * dshot.c — DSHOT300 transmitter, bidirectional GCR receiver, GCR codec.
 *
 * Transmission: TIM1 CH1 PWM + DMA, polled (no ISR needed).
 * Reception (FC): level-sampled at fixed offsets from t_DMA using DWT.
 * GCR codec: shared 4b/5b encode/decode tables.
 */

#include "dshot.h"
#include "app.h"
#include "setup.h"
#include "stm32g4xx_hal.h"

/* ── GCR 4b/5b tables ────────────────────────────────────────────────────── */
/* encode[nibble] → 5-bit GCR code (MSB first in transmission)               */
static const uint8_t gcr_encode[16] = {
    0x19, 0x1B, 0x12, 0x13, 0x16, 0x17, 0x1D, 0x1F,
    0x0E, 0x0F, 0x1C, 0x15, 0x1A, 0x0D, 0x09, 0x1E
};

/* decode[5-bit code] → nibble, 0xFF = invalid code                          */
static const uint8_t gcr_decode_lut[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, /* 0x00–0x07 */
    0xFF, 0x0E, 0xFF, 0xFF, 0xFF, 0x0D, 0x08, 0x09, /* 0x08–0x0F */
    0xFF, 0xFF, 0x02, 0x03, 0xFF, 0x0B, 0x04, 0x05, /* 0x10–0x17 */
    0xFF, 0x00, 0x0C, 0x01, 0x0A, 0x06, 0x0F, 0x07, /* 0x18–0x1F */
};

/* ── TX code (FC only) ───────────────────────────────────────────────────── */
#ifdef BOARD_FC

static uint32_t dshot_dma_buf[DSHOT_BUF_LEN];

static void dshot_build_frame(uint16_t throttle, uint8_t telemetry)
{
    uint16_t value = (uint16_t)((throttle << 1U) | (telemetry & 1U));
    uint16_t crc   = (value ^ (value >> 4U) ^ (value >> 8U)) & 0x0FU;
    uint16_t frame = (uint16_t)((value << 4U) | crc);

    for (int i = 15; i >= 0; i--)
        dshot_dma_buf[15 - i] = (frame & (1U << (unsigned)i)) ? DSHOT_CCR_1 : DSHOT_CCR_0;

    dshot_dma_buf[16] = 0U;
}

void dshot_init(void)
{
    dshot_build_frame(0U, 0U);
}

static uint32_t dshot_tx_start(void)
{
    HAL_DMA_Start(&hdma_dshot,
                  (uint32_t)dshot_dma_buf,
                  (uint32_t)&TIM1->CCR1,
                  DSHOT_BUF_LEN);

    __HAL_TIM_ENABLE_DMA(&htim_dshot, TIM_DMA_CC1);
    HAL_TIM_PWM_Start(&htim_dshot, TIM_CHANNEL_1);
    HAL_DMA_PollForTransfer(&hdma_dshot, HAL_DMA_FULL_TRANSFER, 2U);

    uint32_t t_dma = DWT->CYCCNT;

    HAL_TIM_PWM_Stop(&htim_dshot, TIM_CHANNEL_1);
    __HAL_TIM_DISABLE_DMA(&htim_dshot, TIM_DMA_CC1);

    return t_dma;
}

void dshot_send_frame(uint16_t throttle, uint8_t telemetry)
{
    if (g_dshot_tx_busy) return;
    g_dshot_tx_busy = 1U;
    dshot_build_frame(throttle, telemetry);
    dshot_tx_start();
    g_dshot_tx_busy = 0U;
}

#endif /* BOARD_FC */

/* ── GCR codec ───────────────────────────────────────────────────────────── */

uint32_t dshot_gcr_encode(uint16_t value)
{
    uint32_t stream = 0U;
    for (int n = 3; n >= 0; n--)
        stream = (stream << 5U) | gcr_encode[(value >> (n * 4U)) & 0xFU];
    return stream;   /* 20 bits, nibble3 code at bits[19:15] */
}

uint16_t dshot_gcr_decode(uint32_t gcr_stream)
{
    uint16_t result = 0U;
    for (int n = 3; n >= 0; n--)
    {
        uint8_t code = (uint8_t)((gcr_stream >> (n * 5U)) & 0x1FU);
        uint8_t nib  = gcr_decode_lut[code];
        if (nib == 0xFFU) return 0xFFFFU;   /* invalid GCR code */
        result |= (uint16_t)(nib << (n * 4U));
    }
    return result;
}

uint32_t dshot_decode_erpm_period(uint16_t raw)
{
    if (raw == 0U || raw == 0xFFFFU) return 0U;
    uint8_t  exp      = (raw >> 11U) & 0x1FU;
    uint16_t mantissa = raw & 0x07FFU;
    return (uint32_t)mantissa << exp;
}

/* ── dshot_send_receive (FC only) ────────────────────────────────────────── */
#ifdef BOARD_FC
/*
 * Timing contract with ESC simulator:
 *   ESC starts GCR response exactly GCR_RESPONSE_DELAY_CYCLES (30 µs)
 *   after detecting the falling edge of the last DSHOT bit.
 *
 *   FC samples at t_DMA + GCR_FC_SAMPLE_OFFSET + i*GCR_BIT_CYCLES,
 *   where GCR_FC_SAMPLE_OFFSET = 5679 places the first sample at
 *   mid-bit-0 of the GCR stream (verified algebra in dshot.h).
 *
 *   Pin is inverted: HIGH = GCR '0', LOW = GCR '1'.
 */
uint16_t dshot_send_receive(uint16_t throttle)
{
    if (g_dshot_tx_busy) return 0xFFFFU;
    g_dshot_tx_busy = 1U;

    dshot_build_frame(throttle, 1U);    /* telemetry = 1 */
    uint32_t t_dma = dshot_tx_start();

    /* Switch to input for GCR reception. */
    setup_dshot_pin_input();

    /* Sample 20 GCR bits at fixed offsets from t_dma. */
    uint32_t gcr_raw = 0U;
    for (int i = 0; i < 20; i++)
    {
        uint32_t target = t_dma + GCR_FC_SAMPLE_OFFSET
                          + (uint32_t)((unsigned)i * GCR_BIT_CYCLES);
        while ((DWT->CYCCNT - t_dma) < (target - t_dma));

        uint8_t pin = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_8);
        /* Inverted: pin HIGH = GCR '0', pin LOW = GCR '1'. */
        gcr_raw = (gcr_raw << 1U) | (pin == GPIO_PIN_RESET ? 1U : 0U);
    }

    /* Restore AF output for next TX. */
    setup_dshot_pin_output();

    g_dshot_tx_busy = 0U;

    return dshot_gcr_decode(gcr_raw);
}
#endif /* BOARD_FC */
