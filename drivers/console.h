#ifndef CONSOLE_H
#define CONSOLE_H

#include "hal.h"

/* Consola por UART (VCP del ST-LINK) */
int console_init(uint8_t port, hal_pin_t tx, hal_pin_t rx, uint32_t baud);
void console_printf(const char *fmt, ...);
int console_getc(void);		/* -1 si no hay byte */

#endif
