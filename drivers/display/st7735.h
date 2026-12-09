#ifndef DRV_ST7735_H
#define DRV_ST7735_H

#include "hal.h"

/* TFT 160x80 a color ST7735S por SPI (CS, DC, RST). Sin framebuffer: se dibuja directo con ventanas.
 * x_off / y_off: desplazamiento de la ventana (modulos reales 0.96": 1 y 26; emulador: 0 y 0 si no los modela). */
#define ST7735_W 160
#define ST7735_H 80

typedef struct {
	uint8_t spi_bus;
	hal_pin_t cs, dc, rst;
	uint8_t x_off, y_off;
} st7735_t;

#define ST7735_RGB(r, g, b)	((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define ST7735_BLACK	0x0000
#define ST7735_WHITE	0xFFFF
#define ST7735_RED	ST7735_RGB(255, 0, 0)
#define ST7735_GREEN	ST7735_RGB(0, 255, 0)
#define ST7735_BLUE	ST7735_RGB(0, 0, 255)
#define ST7735_YELLOW	ST7735_RGB(255, 255, 0)
#define ST7735_CYAN	ST7735_RGB(0, 255, 255)

int st7735_init(st7735_t *d, uint8_t spi_bus, hal_pin_t cs, hal_pin_t dc, hal_pin_t rst, uint8_t x_off, uint8_t y_off);
int st7735_fill_rect(st7735_t *d, int x, int y, int w, int h, uint16_t color);
/* Texto 5x7 con escala; devuelve la x final */
int st7735_text(st7735_t *d, int x, int y, const char *s, int scale, uint16_t fg, uint16_t bg);

#endif /* DRV_ST7735_H */
