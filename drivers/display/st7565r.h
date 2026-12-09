#ifndef DRV_ST7565R_H
#define DRV_ST7565R_H

#include "mono_display.h"

/* LCD 128x32 ST7565R por SPI (SCK, MOSI, CS, A0, RST). 4 paginas. Misma secuencia que la practica de SBM. */
typedef struct {
	uint8_t spi_bus;
	hal_pin_t cs, a0, rst;
} st7565r_t;

#define ST7565R_W 128
#define ST7565R_H 32

int st7565r_init(st7565r_t *d, uint8_t spi_bus, hal_pin_t cs, hal_pin_t a0, hal_pin_t rst);
int st7565r_flush(st7565r_t *d, const gfx_t *g);

/* Enlaza d con md (md->fb debe apuntar a un buffer de 128x32) */
void st7565r_bind(mono_display_t *md, st7565r_t *d, uint8_t *buf);

#endif /* DRV_ST7565R_H */
