/*
 * setup.h — Peripheral and GPIO setup prototypes.
 */

#ifndef SETUP_H
#define SETUP_H

/*
 * Initialise all application peripherals (timer, DMA, GPIO).
 * Call once from app_init(), after HAL_Init() and SystemClock_Config()
 * have already run in main().
 */
void setup_init(void);

/*
 * Switch the DSHOT pin (PA8) to AF output (TIM1 CH1).
 * Used in Phase 3 before transmitting each frame.
 */
void setup_dshot_pin_output(void);

/*
 * Switch the DSHOT pin (PA8) to floating input.
 * Used in Phase 3 after transmitting, to receive the ESC GCR response.
 */
void setup_dshot_pin_input(void);

#endif /* SETUP_H */
