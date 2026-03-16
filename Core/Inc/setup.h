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

/*
 * Debug timing pin — PA5, configured as push-pull output in setup_init().
 * FC:  goes HIGH for the duration of the GCR scan window.
 * ESC: goes HIGH for the duration of the GCR bit-bang transmission.
 * Connect to a second scope channel to see timing alignment.
 */
#define DEBUG_PING_PORT  GPIOB
#define DEBUG_PING_PIN   GPIO_PIN_4

#include "stm32g4xx_hal.h"
static inline void debug_ping_high(void)
{
    DEBUG_PING_PORT->BSRR = DEBUG_PING_PIN;
}
static inline void debug_ping_low(void)
{
    DEBUG_PING_PORT->BSRR = (uint32_t)DEBUG_PING_PIN << 16U;
}

#endif /* SETUP_H */
