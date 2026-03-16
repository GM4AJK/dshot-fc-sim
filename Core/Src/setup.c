/*
 * setup.c — Peripheral configuration for the DSHOT FC simulator.
 *
 * DSHOT pin : PA8  — TIM1 CH1 (AF6) for TX, floating input for RX
 * Timer     : TIM1 — PWM mode, 170 MHz, DSHOT300 timing
 * DMA       : DMA1 Channel 2 — TIM1_CH1 request, memory→peripheral
 *
 * Clock assumptions (set by main.c SystemClock_Config):
 *   SYSCLK = HCLK = APB1 = APB2 = 170 MHz
 *   TIM1 input clock = 170 MHz (APB2, no prescaler)
 */

#include "setup.h"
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
    /* ── Enable peripheral clocks ─────────────────────────────────────── */
    __HAL_RCC_TIM1_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_DMAMUX1_CLK_ENABLE();
    /* GPIOA clock already enabled by MX_GPIO_Init() in main.c */

    /* ── Configure PA8 as TIM1 CH1 AF output ──────────────────────────── */
    setup_dshot_pin_output();

    /* ── Configure TIM1 for DSHOT300 PWM ──────────────────────────────── */
    /*
     *  Bit period : ARR+1 = 566 counts @ 170 MHz = 3.329 µs
     *  PSC = 0  →  timer clock = 170 MHz
     *  PWM Mode 1: output HIGH while CNT < CCR, LOW otherwise.
     */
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
    oc.Pulse       = 0U;          /* idle low */
    oc.OCPolarity  = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode  = TIM_OCFAST_DISABLE;
    oc.OCIdleState = TIM_OCIDLESTATE_RESET;
    HAL_TIM_PWM_ConfigChannel(&htim_dshot, &oc, TIM_CHANNEL_1);

    /* Force main output enable (required for advanced timer TIM1). */
    __HAL_TIM_MOE_ENABLE(&htim_dshot);

    /* ── Configure DMA1 Channel 2 for TIM1 CH1 ────────────────────────── */
    /*
     *  DMAMUX routes TIM1_CH1 request to DMA1 Channel 2.
     *  Each CC1 compare event transfers one 32-bit word from
     *  dshot_dma_buf[] to TIM1->CCR1.
     */
    hdma_dshot.Instance                 = DMA1_Channel2;
    hdma_dshot.Init.Request             = DMA_REQUEST_TIM1_CH1;
    hdma_dshot.Init.Direction           = DMA_MEMORY_TO_PERIPH;
    hdma_dshot.Init.PeriphInc           = DMA_PINC_DISABLE;
    hdma_dshot.Init.MemInc              = DMA_MINC_ENABLE;
    hdma_dshot.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;   /* CCR1 = 32-bit */
    hdma_dshot.Init.MemDataAlignment    = DMA_MDATAALIGN_WORD;
    hdma_dshot.Init.Mode                = DMA_NORMAL;
    hdma_dshot.Init.Priority            = DMA_PRIORITY_HIGH;
    HAL_DMA_Init(&hdma_dshot);

    /* Link DMA handle to TIM handle so HAL macros find it. */
    __HAL_LINKDMA(&htim_dshot, hdma[TIM_DMA_ID_CC1], hdma_dshot);
}
