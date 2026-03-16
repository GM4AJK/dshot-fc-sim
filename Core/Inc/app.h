/*
 * app.h — Application globals and entry points.
 *
 * All globals are DEFINED in app.c and declared extern here.
 * No other file may define globals.
 *
 * HOW TO HOOK INTO main.c (USER CODE sections):
 *   USER CODE BEGIN Includes  →  #include "app.h"
 *   USER CODE BEGIN 2         →  app_init();
 *   USER CODE BEGIN WHILE     →  while (1) { app_loop();
 */

#ifndef APP_H
#define APP_H

#include "build_config.h"
#include "stm32g4xx_hal.h"
#include <stdint.h>

/* ── HAL peripheral handles (TIM1 + DMA for DSHOT TX, FC only) ──────────── */
extern TIM_HandleTypeDef htim_dshot;
extern DMA_HandleTypeDef hdma_dshot;

/* ── Shared state ────────────────────────────────────────────────────────── */
extern uint32_t          g_last_erpm;      /* last decoded eRPM              */

#ifdef BOARD_FC
/* ── FC state ────────────────────────────────────────────────────────────── */
extern uint16_t          g_throttle;       /* 0–2047                         */
extern uint8_t           g_armed;          /* 0 = disarmed                   */
extern uint8_t           g_stream_erpm;    /* 1 = stream eRPM at 10 Hz       */
extern volatile uint8_t  g_dshot_tx_busy;
#endif

#ifdef BOARD_ESC
/* ── ESC state ───────────────────────────────────────────────────────────── */
extern uint16_t          g_rx_throttle;    /* last received throttle         */
extern uint8_t           g_rx_telemetry;   /* telemetry bit from last frame  */
extern uint32_t          g_dshot_last_fall;/* DWT timestamp of last bit fall */
#endif

/* ── Entry points ────────────────────────────────────────────────────────── */
void app_init(void);
void app_loop(void);

#endif /* APP_H */
