/*
 * setup.h — Peripheral and GPIO setup.
 */

#ifndef SETUP_H
#define SETUP_H

/*
 * Initialise all application peripherals.
 * Call once from app_init(), after HAL_Init() and SystemClock_Config().
 *
 * FC:  configures TIM1 PWM + DMA1 Ch2, enables DWT, sets PA8 as AF output.
 * ESC: enables DWT only, sets PA8 as floating input.
 */
void setup_init(void);

/* Switch PA8 to TIM1 CH1 AF output (for DSHOT TX). */
void setup_dshot_pin_output(void);

/* Switch PA8 to floating input (for bidirectional GCR RX window). */
void setup_dshot_pin_input(void);

#endif /* SETUP_H */
