/*
 * usb_cmd.h — USB/UART serial command parser public API.
 *
 * Commands (ASCII, terminated with '\n' or '\r\n'):
 *   T <0-2047>  Set throttle value
 *   D <0|1>     Disarm (0) / arm (1)
 *   R           Print last received eRPM
 *   S           Start streaming eRPM (10 Hz)
 *   X           Stop streaming eRPM
 */

#ifndef USB_CMD_H
#define USB_CMD_H

/* Initialise command parser state. Call once from app_init(). */
void usb_cmd_init(void);

/*
 * Poll for an incoming byte and process it. Non-blocking.
 * Call repeatedly from app_loop().
 */
void usb_cmd_process(void);

#endif /* USB_CMD_H */
