/*
 * dshot.h — DSHOT300 TX frame build, DMA buffer management, and
 *            bidirectional RX decode (Phase 3 stubs included).
 */

#ifndef DSHOT_H
#define DSHOT_H

#include <stdint.h>

/*
 * DSHOT300 timing at 170 MHz system clock
 *
 *   Bit period   = 566 counts  = 3.329 µs  (target 3.333 µs)
 *   '1' high     = 425 counts  = 2.500 µs  (75% duty)
 *   '0' high     = 213 counts  = 1.253 µs  (≈37.5% duty)
 *
 * DMA buffer: 16 CCR values (one per bit, MSB first) + 1 trailing zero
 * to hold the line low after the last bit.
 */
#define DSHOT_ARR       565U    /* ARR = period - 1 (TIM counts 0..ARR)  */
#define DSHOT_CCR_1     425U    /* Compare value for a '1' bit           */
#define DSHOT_CCR_0     213U    /* Compare value for a '0' bit           */
#define DSHOT_BUF_LEN   17U     /* 16 data bits + 1 trailing zero        */

/* ── Public API ──────────────────────────────────────────────────────────── */

/* Initialise DSHOT (called once from app_init). */
void dshot_init(void);

/*
 * Build and transmit one DSHOT frame.
 *   throttle : 0 = disarm, 48–2047 = throttle (1–47 reserved)
 *   telemetry: 1 = request eRPM reply from ESC
 *
 * Blocks for ~60 µs (DMA transfer duration) then returns.
 * Must not be called while g_dshot_tx_busy == 1.
 */
void dshot_send_frame(uint16_t throttle, uint8_t telemetry);

#endif /* DSHOT_H */
