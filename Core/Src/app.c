/*
 * app.c — Application entry points and global variable definitions.
 *
 * All globals for the entire application are defined here and
 * declared extern in app.h.
 */

#include "app.h"
#include "dshot.h"
#include "setup.h"
#include "usb_cmd.h"
#include <stdio.h>

/* ── HAL peripheral handles ──────────────────────────────────────────────── */
TIM_HandleTypeDef htim_dshot;
DMA_HandleTypeDef hdma_dshot;

/* ── Application state ───────────────────────────────────────────────────── */
uint16_t         g_throttle     = 0;
uint8_t          g_armed        = 0;
uint32_t         g_last_erpm    = 0;
uint8_t          g_stream_erpm  = 0;
volatile uint8_t g_dshot_tx_busy = 0;

/* ── app_init ────────────────────────────────────────────────────────────── */
void app_init(void)
{
    setup_init();
    dshot_init();
    usb_cmd_init();
}

/* ── app_loop ────────────────────────────────────────────────────────────── */
/*
 * Called repeatedly from main(). Sends DSHOT frames at ~1 kHz (one per
 * SysTick ms) and polls the UART command parser.
 *
 * Phase 1: TX only — telemetry bit is set when armed so the ESC knows
 * to respond, but the response is not yet decoded.
 */
void app_loop(void)
{
    static uint32_t last_frame_ms = 0;
    uint32_t now = HAL_GetTick();

    if ((now - last_frame_ms) >= 1U)
    {
        last_frame_ms = now;

        if (g_armed)
            dshot_send_frame(g_throttle, 1U);
        else
            dshot_send_frame(0U, 0U);
    }

    usb_cmd_process();

    if (g_stream_erpm)
    {
        static uint32_t last_erpm_ms = 0;
        if ((now - last_erpm_ms) >= 100U)   /* 10 Hz eRPM print */
        {
            last_erpm_ms = now;
            printf("eRPM:%lu\r\n", (unsigned long)g_last_erpm);
        }
    }
}
