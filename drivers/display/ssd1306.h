#ifndef DRV_SSD1306_H
#define DRV_SSD1306_H

#include "mono_display.h"

/* OLED 128x64 SSD1306 por I2C (0x3C) o SPI (CS, DC, RST) */
#define SSD1306_W 128
#define SSD1306_H 64
#define SSD1306_I2C_ADDR 0x3C

typedef struct {
	uint8_t spi;			/* 0 = I2C, 1 = SPI */
	uint8_t bus;			/* bus I2C o SPI */
	uint8_t addr;			/* I2C */
	hal_pin_t cs, dc, rst;		/* SPI */
} ssd1306_t;

int ssd1306_init_i2c(ssd1306_t *d, uint8_t bus, uint8_t addr7);
int ssd1306_init_spi(ssd1306_t *d, uint8_t bus, hal_pin_t cs, hal_pin_t dc, hal_pin_t rst);
int ssd1306_flush(ssd1306_t *d, const gfx_t *g);
void ssd1306_bind(mono_display_t *md, ssd1306_t *d, uint8_t *buf);

#endif /* DRV_SSD1306_H */
