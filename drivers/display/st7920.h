#ifndef DRV_ST7920_H
#define DRV_ST7920_H

#include "mono_display.h"

/* LCD grafico 12864B V2.0 (ST7920) en modo serie por SPI: solo SCK, MOSI y CS (RST opcional). 128x64 */
#define ST7920_W 128
#define ST7920_H 64

typedef struct {
	uint8_t spi_bus;
	hal_pin_t cs, rst;
} st7920_t;

/* El bus SPI debe estar en modo 3 y <= 1 MHz */
int st7920_init(st7920_t *d, uint8_t spi_bus, hal_pin_t cs, hal_pin_t rst);
int st7920_flush(st7920_t *d, const gfx_t *g);
void st7920_bind(mono_display_t *md, st7920_t *d, uint8_t *buf);

#endif /* DRV_ST7920_H */
