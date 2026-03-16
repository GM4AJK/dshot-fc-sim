/*
 * dshot.h — DSHOT300 TX, bidirectional GCR RX, and shared GCR codec.
 */

#ifndef DSHOT_H
#define DSHOT_H

#include "build_config.h"
#include <stdint.h>

/* ── DSHOT timing @ 170 MHz (default: DSHOT600; define DSHOT300 to override) */
#ifdef DSHOT300
#define DSHOT_ARR                565U   /* period  = 566 counts = 3.329 µs   */
#define DSHOT_CCR_1              424U   /* '1' bit = 2.494 µs high            */
#define DSHOT_CCR_0              212U   /* '0' bit = 1.247 µs high            */
#define DSHOT_BIT_PERIOD_CYCLES  566U   /* ARR+1 counts                       */
#define DSHOT_THRESHOLD_CYCLES   318U   /* midpoint between CCR_0 and CCR_1   */
#else /* DSHOT600 */
#define DSHOT_ARR                282U   /* period  = 283 counts = 1.665 µs   */
#define DSHOT_CCR_1              212U   /* '1' bit = 1.247 µs high            */
#define DSHOT_CCR_0              106U   /* '0' bit = 0.624 µs high            */
#define DSHOT_BIT_PERIOD_CYCLES  283U   /* ARR+1 counts                       */
#define DSHOT_THRESHOLD_CYCLES   159U   /* midpoint between CCR_0 and CCR_1   */
#endif
#define DSHOT_BUF_LEN            17U    /* 16 bits + 1 trailing zero (both)   */

/* ── GCR (bidirectional response) timing @ 170 MHz ──────────────────────── */
/*
 * GCR bit rate = DSHOT300 × 5/4 = 375 kbps → bit period = 2.667 µs = 453 cts
 *
 * GCR encode table (4-bit nibble → 5-bit code):
 * TODO: verify entries 0xB and 0xC against TwinTurboESC/Docs/ before
 *       connecting a real ESC — two-board testing is self-consistent.
 *
 *   0→0x19  1→0x1B  2→0x12  3→0x13  4→0x16  5→0x17  6→0x1D  7→0x1F
 *   8→0x0E  9→0x0F  A→0x1C  B→0x15  C→0x1A  D→0x0D  E→0x09  F→0x1E
 *
 * Signal is transmitted INVERTED: GCR '0' → pin HIGH, GCR '1' → pin LOW.
 */
#define GCR_BIT_CYCLES           453U   /* 2.667 µs at 170 MHz                */
#define GCR_RESPONSE_DELAY_CYCLES 5100U /* ESC waits 30 µs after frame end    */

/*
 * t_DMA is captured just after UEV16 (trailing-zero DMA write), which is
 * frame_end_offset = (ARR+1 - last_ccr) cycles AFTER the last bit's falling
 * edge.  ESC response starts at: t_DMA - frame_end_offset + GCR_RESPONSE_DELAY.
 * (GCR_FC_SAMPLE_OFFSET retained for reference only; not used by current code.)
 */
#define GCR_FC_SAMPLE_OFFSET     5679U   /* legacy — not used */

/* ── Public API ──────────────────────────────────────────────────────────── */

#ifdef BOARD_FC
/* Initialise DSHOT. */
void dshot_init(void);

/* Build and transmit one DSHOT frame (blocks ~60 µs). */
void dshot_send_frame(uint16_t throttle, uint8_t telemetry);


/*
 * Send DSHOT frame with telemetry=1 and capture the GCR response.
 * Returns 16-bit eRPM period value, or 0xFFFF on timeout / decode error.
 * Blocks for ~120 µs total (TX + RX window).
 */
uint16_t dshot_send_receive(uint16_t throttle);
#endif /* BOARD_FC */

/*
 * Decode a 16-bit raw eRPM period value to microseconds.
 *   raw = (exponent[15:11] << 11) | mantissa[10:0]
 *   period_µs = mantissa << exponent
 * Returns 0 if raw == 0 (motor stopped).
 */
uint32_t dshot_decode_erpm_period(uint16_t raw);

/*
 * GCR codec — shared between FC (decode) and ESC (encode/decode).
 */
uint32_t dshot_gcr_encode(uint16_t value);           /* 16-bit → 20-bit GCR  */
uint16_t dshot_gcr_decode(uint32_t gcr_stream);      /* 20-bit GCR → 16-bit  */

#endif /* DSHOT_H */
