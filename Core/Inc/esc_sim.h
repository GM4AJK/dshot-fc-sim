/*
 * esc_sim.h — Simulated ESC role: DSHOT RX + GCR eRPM response.
 */

#ifndef ESC_SIM_H
#define ESC_SIM_H

#include "build_config.h"

#ifdef BOARD_ESC

#include <stdint.h>

/*
 * Initialise ESC simulator. Call once from app_init().
 * PA8 must already be configured as floating input by setup_init().
 */
void esc_sim_init(void);

/*
 * Main ESC loop body. Blocks until a DSHOT frame arrives, then:
 *   - decodes throttle and telemetry bit
 *   - if telemetry=1, waits 30 µs and sends GCR-encoded simulated eRPM
 *   - prints received throttle over UART
 * Call repeatedly from app_loop().
 */
void esc_sim_loop(void);

#endif /* BOARD_ESC */
#endif /* ESC_SIM_H */
