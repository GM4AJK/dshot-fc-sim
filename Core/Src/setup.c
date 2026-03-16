/*
 * setup.c — Peripheral configuration.
 *
 * DSHOT pin: PA8 (TIM1 CH1, AF6 for TX; floating input for RX)
 * Timer:     TIM1 PWM, 170 MHz, DSHOT300 (FC only)
 * DMA:       DMA1 Channel 2, TIM1_CH1 request (FC only)
 * DWT:       cycle counter enabled for both roles
 */

#include "setup.h"
#include "build_config.h"
#include "app.h"
#include "dshot.h"
#include "stm32g4xx_hal.h"

/* ── setup_dshot_pin_output ──────────────────────────────────────────────── */
void setup_dshot_pin_output(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin       = GPIO_PIN_8;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF6_TIM1;
    HAL_GPIO_Init(GPIOA, &gpio);
}

/* ── setup_dshot_pin_input ───────────────────────────────────────────────── */
void setup_dshot_pin_input(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = GPIO_PIN_8;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
}

/* ── setup_init ──────────────────────────────────────────────────────────── */
void setup_init(void)
{
    /* ── Enable DWT cycle counter (both roles) ─────────────────────────── */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT       = 0U;
    DWT->CTRL        |= DWT_CTRL_CYCCNTENA_Msk;

    /* ── Debug timing pin PB4 (both roles) ──────────────────────────────── */
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
        GPIO_InitTypeDef gpio_dbg = {0};
        gpio_dbg.Pin   = DEBUG_PING_PIN;
        gpio_dbg.Mode  = GPIO_MODE_OUTPUT_PP;
        gpio_dbg.Pull  = GPIO_NOPULL;
        gpio_dbg.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(DEBUG_PING_PORT, &gpio_dbg);
        debug_ping_low();
    }

#ifdef BOARD_FC
    /* ── Enable peripheral clocks ──────────────────────────────────────── */
    __HAL_RCC_TIM1_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_DMAMUX1_CLK_ENABLE();
    /* GPIOA clock already enabled by MX_GPIO_Init() in main.c */

    /* ── PA8 as TIM1 CH1 AF6 output ────────────────────────────────────── */
    setup_dshot_pin_output();

    /* ── TIM1 for DSHOT300 PWM ──────────────────────────────────────────── */
    /*   Re-configures TIM1 after MX_TIM1_Init() (which used ARR=65535).   */
    htim_dshot.Instance               = TIM1;
    htim_dshot.Init.Prescaler         = 0U;
    htim_dshot.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim_dshot.Init.Period            = DSHOT_ARR;
    htim_dshot.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim_dshot.Init.RepetitionCounter = 0U;
    htim_dshot.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_PWM_Init(&htim_dshot);

    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode      = TIM_OCMODE_PWM1;
    oc.Pulse       = 0U;
    oc.OCPolarity  = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode  = TIM_OCFAST_DISABLE;
    oc.OCIdleState = TIM_OCIDLESTATE_RESET;
    HAL_TIM_PWM_ConfigChannel(&htim_dshot, &oc, TIM_CHANNEL_1);

    __HAL_TIM_MOE_ENABLE(&htim_dshot);

    /* ── DMA1 Channel 2 for TIM1 CH1 ────────────────────────────────────── */
    hdma_dshot.Instance                 = DMA1_Channel2;
    hdma_dshot.Init.Request             = DMA_REQUEST_TIM1_CH1;
    hdma_dshot.Init.Direction           = DMA_MEMORY_TO_PERIPH;
    hdma_dshot.Init.PeriphInc           = DMA_PINC_DISABLE;
    hdma_dshot.Init.MemInc              = DMA_MINC_ENABLE;
    hdma_dshot.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    hdma_dshot.Init.MemDataAlignment    = DMA_MDATAALIGN_WORD;
    hdma_dshot.Init.Mode                = DMA_NORMAL;
    hdma_dshot.Init.Priority            = DMA_PRIORITY_HIGH;
    HAL_DMA_Init(&hdma_dshot);

    __HAL_LINKDMA(&htim_dshot, hdma[TIM_DMA_ID_CC1], hdma_dshot);
#endif /* BOARD_FC */

#ifdef BOARD_ESC
    /* ESC uses polling + bit-bang — no timer needed. */
    /* MX_TIM1_Init() will have run before app_init(), configuring PA8 as   */
    /* TIM1 AF. Switch it back to floating input for DSHOT reception.       */
    setup_dshot_pin_input();
#endif /* BOARD_ESC */
}
