/*
 * usb_cmd.h — USB/UART serial command parser (FC role only).
 */

#ifndef USB_CMD_H
#define USB_CMD_H

#include "build_config.h"

#ifdef BOARD_FC

void usb_cmd_init(void);
void usb_cmd_process(void);

#endif /* BOARD_FC */
#endif /* USB_CMD_H */
