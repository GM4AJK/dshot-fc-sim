/*
 * app.c — Global variable definitions and role-dispatched entry points.
 */

#include "app.h"
#include "dshot.h"
#include "setup.h"
#include <stdio.h>

#ifdef BOARD_FC
#include "usb_cmd.h"
#endif

#ifdef BOARD_ESC
#include "esc_sim.h"
#endif

/* ── HAL peripheral handles ──────────────────────────────────────────────── */
TIM_HandleTypeDef htim_dshot;
DMA_HandleTypeDef hdma_dshot;

/* ── Shared globals ──────────────────────────────────────────────────────── */
uint32_t g_last_erpm = 0;

#ifdef BOARD_FC
/* ── FC globals ──────────────────────────────────────────────────────────── */
uint16_t         g_throttle     = 0;
uint8_t          g_armed        = 0;
uint8_t          g_stream_erpm  = 0;
volatile uint8_t g_dshot_tx_busy = 0;
#endif

#ifdef BOARD_ESC
/* ── ESC globals ─────────────────────────────────────────────────────────── */
uint16_t  g_rx_throttle   = 0;
uint8_t   g_rx_telemetry  = 0;
uint32_t  g_dshot_last_fall = 0;
#endif

/* ════════════════════════════════════════════════════════════════════════════
 * app_init
 * ════════════════════════════════════════════════════════════════════════════ */
void app_init(void)
{
    setup_init();

#ifdef BOARD_FC
    dshot_init();
    usb_cmd_init();
    printf("BOARD: FC\r\n");
#endif

#ifdef BOARD_ESC
    esc_sim_init();
    printf("BOARD: ESC SIM\r\n");
#endif
}

/* ════════════════════════════════════════════════════════════════════════════
 * app_loop
 * ════════════════════════════════════════════════════════════════════════════ */
void app_loop(void)
{
#ifdef BOARD_FC
    static uint32_t last_frame_ms = 0;
    uint32_t now = HAL_GetTick();

    /* Send DSHOT frame at ~1 kHz. */
    if ((now - last_frame_ms) >= 1U)
    {
        last_frame_ms = now;

        if (g_armed)
        {
            uint16_t raw = dshot_send_receive(g_throttle);
            if (raw != 0xFFFFU)
            {
                uint32_t period_us = dshot_decode_erpm_period(raw);
                g_last_erpm = period_us ? (60000000UL / period_us) : 0UL;
            }
        }
        else
        {
            dshot_send_frame(0U, 0U);
        }
    }

    usb_cmd_process();

    if (g_stream_erpm)
    {
        static uint32_t last_erpm_ms = 0;
        if ((now - last_erpm_ms) >= 100U)
        {
            last_erpm_ms = now;
            printf("eRPM:%lu\r\n", (unsigned long)g_last_erpm);
        }
    }
#endif

#ifdef BOARD_ESC
    esc_sim_loop();
#endif
}
