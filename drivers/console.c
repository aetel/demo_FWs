#include "console.h"
#include <stdarg.h>
#include <stdio.h>

#define BUF_SIZE 128U

static uint8_t port_id;
static uint8_t ready;
static char buf[BUF_SIZE];

int console_init(uint8_t port, hal_pin_t tx, hal_pin_t rx, uint32_t baud) {
	port_id = port;
	ready = (hal_uart_init(port, tx, rx, baud) == 0);
	return ready ? 0 : -1;
}

void console_printf(const char *fmt, ...) {
	va_list ap;
	int n;

	if (!ready) return;
	va_start(ap, fmt);
	n = vsnprintf(buf, BUF_SIZE, fmt, ap);
	va_end(ap);
	if (n <= 0) return;
	if (n >= (int)BUF_SIZE) n = BUF_SIZE - 1;
	hal_uart_write(port_id, (const uint8_t *)buf, (uint16_t)n);
}

int console_getc(void) {
	uint8_t b;

	if (!ready) return -1;
	return (hal_uart_read(port_id, &b) == 1) ? (int)b : -1;
}
