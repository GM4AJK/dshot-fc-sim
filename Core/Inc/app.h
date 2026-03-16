/*
 * app.h — Application globals and entry points.
 *
 * All globals are DEFINED in app.c and declared extern here.
 * No other file may define globals.
 *
 * HOW TO HOOK INTO main.c (add to USER CODE sections):
 *   USER CODE BEGIN Includes  →  #include "app.h"
 *   USER CODE BEGIN 2         →  app_init();
 *   USER CODE BEGIN WHILE     →  while (1) { app_loop();
 */

#ifndef APP_H
#define APP_H

#include "stm32g4xx_hal.h"
#include <stdint.h>

/* ── HAL peripheral handles ──────────────────────────────────────────────── */
extern TIM_HandleTypeDef htim_dshot;
extern DMA_HandleTypeDef hdma_dshot;

/* ── Application state ───────────────────────────────────────────────────── */
extern uint16_t          g_throttle;       /* 0–2047 throttle value          */
extern uint8_t           g_armed;          /* 0 = disarmed, 1 = armed        */
extern uint32_t          g_last_erpm;      /* last decoded eRPM (Phase 3)    */
extern uint8_t           g_stream_erpm;    /* 1 = streaming eRPM to PC       */
extern volatile uint8_t  g_dshot_tx_busy;  /* 1 = DMA transfer in progress   */

/* ── Entry points (call from main.c USER CODE sections) ─────────────────── */
void app_init(void);
void app_loop(void);

#endif /* APP_H */
