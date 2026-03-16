/*
 * esc_sim.c — Simulated ESC: DSHOT300 RX (polling) + GCR eRPM TX (bit-bang).
 *
 * DSHOT RX:
 *   Polls PA8 with DWT timing. Measures high-pulse width of each bit;
 *   >319 cycles = '1', else '0'. Records DWT timestamp of last falling edge
 *   (g_dshot_last_fall) for precise response timing.
 *
 * GCR TX:
 *   After GCR_RESPONSE_DELAY_CYCLES (30 µs) from g_dshot_last_fall,
 *   bit-bangs 20 inverted NRZ GCR bits on PA8 at GCR_BIT_CYCLES each.
 *   Signal is inverted: GCR '0' → pin HIGH, GCR '1' → pin LOW.
 *
 * eRPM simulation:
 *   period_µs = 60,000,000 / (throttle * 50)  for throttle >= 48
 *   Encoded as (exponent << 11) | mantissa where period = mantissa << exp.
 *
 * NOTE: GCR table entries 0xB, 0xC must be verified against TwinTurboESC
 *       before connecting a real ESC. Two-board testing is self-consistent.
 */

#include "build_config.h"
#ifdef BOARD_ESC

#include "esc_sim.h"
#include "app.h"
#include "dshot.h"
#include "setup.h"
#include "stm32g4xx_nucleo.h"
#include <stdio.h>

/* ── Timeout constants ───────────────────────────────────────────────────── */
#define FRAME_WAIT_TIMEOUT  (170000U * 100U)  /* 100 ms max between frames   */
#define BIT_TIMEOUT         (DSHOT_BIT_PERIOD_CYCLES * 4U)

/* ── esc_sim_init ────────────────────────────────────────────────────────── */
void esc_sim_init(void)
{
    /* PA8 is already floating input from setup_init(). Nothing else needed. */
}

/* ── wait_high / wait_low (polling with DWT timeout) ─────────────────────── */
static uint8_t wait_high(uint32_t timeout_cycles)
{
    uint32_t t0 = DWT->CYCCNT;
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_8) == GPIO_PIN_RESET)
        if ((DWT->CYCCNT - t0) > timeout_cycles) return 0U;
    return 1U;
}

static uint8_t wait_low(uint32_t timeout_cycles)
{
    uint32_t t0 = DWT->CYCCNT;
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_8) != GPIO_PIN_RESET)
        if ((DWT->CYCCNT - t0) > timeout_cycles) return 0U;
    return 1U;
}

/* ── receive_dshot_frame ─────────────────────────────────────────────────── */
/*
 * Blocks until 16-bit DSHOT frame received (or timeout).
 * Sets g_dshot_last_fall to DWT timestamp of falling edge of last bit.
 * Returns 1 on success, 0 on timeout.
 */
static uint8_t receive_dshot_frame(uint16_t *frame_out)
{
    uint16_t frame = 0U;

    /* Wait for the start of the frame (first rising edge). */
    if (!wait_high(FRAME_WAIT_TIMEOUT)) return 0U;

    for (int bit = 15; bit >= 0; bit--)
    {
        /* At rising edge: measure high time. */
        uint32_t t_rise = DWT->CYCCNT;
        if (!wait_low(BIT_TIMEOUT)) return 0U;
        uint32_t t_fall = DWT->CYCCNT;

        g_dshot_last_fall = t_fall;   /* update every bit, last one survives */

        if ((t_fall - t_rise) > DSHOT_THRESHOLD_CYCLES)
            frame |= (uint16_t)(1U << (unsigned)bit);

        /* Wait for next rising edge (except after the last bit). */
        if (bit > 0)
            if (!wait_high(BIT_TIMEOUT)) return 0U;
    }

    *frame_out = frame;
    return 1U;
}

/* ── encode_erpm_period ──────────────────────────────────────────────────── */
static uint16_t encode_erpm_period(uint32_t period_us)
{
    if (period_us == 0U) return 0U;
    uint8_t exp = 0U;
    while (((period_us >> exp) > 2047U) && (exp < 31U)) exp++;
    return (uint16_t)((exp << 11U) | (period_us >> exp));
}

/* ── send_gcr_response ───────────────────────────────────────────────────── */
/*
 * Wait GCR_RESPONSE_DELAY_CYCLES from g_dshot_last_fall, then bit-bang
 * 20 GCR bits on PA8. PA8 returned to input after transmission.
 *
 * Interrupts are disabled during the bit-bang loop to guarantee timing.
 */
static void send_gcr_response(uint16_t erpm_raw)
{
    uint32_t gcr_stream = dshot_gcr_encode(erpm_raw);

    /* Wait for 30 µs response delay from last falling edge. */
    while ((DWT->CYCCNT - g_dshot_last_fall) < GCR_RESPONSE_DELAY_CYCLES);

    /* Switch PA8 to push-pull output. */
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_8;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* Bit-bang 20 GCR bits, MSB first. Inverted: '0'→HIGH, '1'→LOW. */
    __disable_irq();
    debug_ping_high();   /* PA5 HIGH = ESC actively transmitting GCR */
    uint32_t t0 = DWT->CYCCNT;
    for (int i = 0; i < 20; i++)
    {
        uint8_t gcr_bit = (uint8_t)((gcr_stream >> (19U - (unsigned)i)) & 1U);
        if (gcr_bit)
            GPIOA->BSRR = (uint32_t)GPIO_PIN_8 << 16U;  /* pin LOW  (GCR '1') */
        else
            GPIOA->BSRR = GPIO_PIN_8;                    /* pin HIGH (GCR '0') */

        /* Wait until end of this bit period. */
        while ((DWT->CYCCNT - t0) < (uint32_t)((unsigned)(i + 1) * GCR_BIT_CYCLES));
    }

    /* Return line LOW (idle) before releasing. */
    GPIOA->BSRR = (uint32_t)GPIO_PIN_8 << 16U;
    debug_ping_low();    /* PA5 LOW = GCR transmission complete */
    __enable_irq();

    /* Switch back to floating input for next DSHOT frame. */
    setup_dshot_pin_input();
}

/* ── decode_dshot ────────────────────────────────────────────────────────── */
static void decode_dshot(uint16_t frame, uint16_t *throttle_out, uint8_t *telem_out)
{
    *telem_out   = (frame >> 4U) & 1U;
    *throttle_out = (frame >> 5U);
    /* CRC check omitted for brevity — add if needed. */
}

/* ── esc_sim_loop ────────────────────────────────────────────────────────── */
void esc_sim_loop(void)
{
    uint16_t raw_frame;

    if (!receive_dshot_frame(&raw_frame))
        return;   /* timeout — just retry next call */

    uint16_t throttle;
    uint8_t  telemetry;
    decode_dshot(raw_frame, &throttle, &telemetry);

    g_rx_throttle  = throttle;
    g_rx_telemetry = telemetry;

    /* Simulate eRPM proportional to throttle. */
    uint16_t erpm_raw = 0U;
    if (throttle >= 48U)
    {
        uint32_t period_us = 60000000UL / ((uint32_t)throttle * 50UL);
        erpm_raw = encode_erpm_period(period_us);
        g_last_erpm = period_us ? (60000000UL / period_us) : 0UL;
    }
    else
    {
        g_last_erpm = 0UL;
    }

    if (telemetry)
        send_gcr_response(erpm_raw);

    /* Print received throttle at ~10 Hz (every ~100 ms worth of frames).   */
    static uint16_t print_count = 0U;
    if (++print_count >= 100U)
    {
        print_count = 0U;
        printf("T:%u eRPM:%lu\r\n", throttle, (unsigned long)g_last_erpm);
    }
}

#endif /* BOARD_ESC */
