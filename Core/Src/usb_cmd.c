/*
 * usb_cmd.c — ASCII command parser over LPUART1 (ST-LINK virtual COM port).
 *
 * Uses hcom_uart[COM1] from the BSP (already initialised in main.c).
 * Receives bytes non-blockingly and assembles lines. On newline, the
 * completed line is dispatched to the command handler.
 */

#include "usb_cmd.h"
#include "app.h"
#include "stm32g4xx_nucleo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CMD_BUF_LEN  32U

static char  cmd_buf[CMD_BUF_LEN];
static uint8_t cmd_len = 0U;

/* ── usb_cmd_init ────────────────────────────────────────────────────────── */
void usb_cmd_init(void)
{
    cmd_len = 0U;
    memset(cmd_buf, 0, sizeof(cmd_buf));
    printf("DSHOT FC SIM ready\r\n");
}

/* ── dispatch ────────────────────────────────────────────────────────────── */
static void dispatch(const char *line)
{
    if (line[0] == 'T' || line[0] == 't')
    {
        long val = strtol(&line[1], NULL, 10);
        if (val >= 0 && val <= 2047)
        {
            g_throttle = (uint16_t)val;
            printf("OK T=%d\r\n", (int)g_throttle);
        }
        else
        {
            printf("ERR T range 0-2047\r\n");
        }
    }
    else if (line[0] == 'D' || line[0] == 'd')
    {
        int val = (int)strtol(&line[1], NULL, 10);
        g_armed = (val != 0) ? 1U : 0U;
        printf("OK %s\r\n", g_armed ? "ARMED" : "DISARMED");
    }
    else if (line[0] == 'R' || line[0] == 'r')
    {
        printf("eRPM:%lu\r\n", (unsigned long)g_last_erpm);
    }
    else if (line[0] == 'S' || line[0] == 's')
    {
        g_stream_erpm = 1U;
        printf("OK STREAM ON\r\n");
    }
    else if (line[0] == 'X' || line[0] == 'x')
    {
        g_stream_erpm = 0U;
        printf("OK STREAM OFF\r\n");
    }
    else
    {
        printf("ERR unknown cmd\r\n");
    }
}

/* ── usb_cmd_process ─────────────────────────────────────────────────────── */
void usb_cmd_process(void)
{
    uint8_t byte;

    /* Clear any receive errors (overrun, framing, noise) that would block RX. */
    if (__HAL_UART_GET_FLAG(&hcom_uart[COM1], UART_FLAG_ORE) ||
        __HAL_UART_GET_FLAG(&hcom_uart[COM1], UART_FLAG_FE)  ||
        __HAL_UART_GET_FLAG(&hcom_uart[COM1], UART_FLAG_NE))
    {
        __HAL_UART_CLEAR_FLAG(&hcom_uart[COM1],
                              UART_CLEAR_OREF | UART_CLEAR_FEF | UART_CLEAR_NEF);
    }

    /* Return immediately if no byte waiting. */
    if (!__HAL_UART_GET_FLAG(&hcom_uart[COM1], UART_FLAG_RXNE))
        return;

    /* Read directly from data register — bypasses HAL state machine. */
    byte = (uint8_t)(hcom_uart[COM1].Instance->RDR & 0xFFU);

    if (byte == '\r' || byte == '\n')
    {
        if (cmd_len > 0U)
        {
            cmd_buf[cmd_len] = '\0';
            dispatch(cmd_buf);
            cmd_len = 0U;
        }
        return;
    }

    if (cmd_len < (CMD_BUF_LEN - 1U))
    {
        cmd_buf[cmd_len++] = (char)byte;
    }
    /* Silently drop bytes when buffer is full. */
}
