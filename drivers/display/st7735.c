#include "st7735.h"
#include "../gfx/gfx.h"

static int wr(st7735_t *d, const uint8_t *b, uint16_t n, int data) {
	int r;

	hal_gpio_write(d->cs, 0);
	hal_gpio_write(d->dc, data ? 1 : 0);
	r = hal_spi_transfer(d->spi_bus, b, NULL, n);
	hal_gpio_write(d->cs, 1);
	return r;
}

static int cmd(st7735_t *d, uint8_t c, const uint8_t *args, uint8_t n) {
	if (wr(d, &c, 1, 0) != 0) return -1;
	return (n == 0) ? 0 : wr(d, args, n, 1);
}

int st7735_init(st7735_t *d, uint8_t spi_bus, hal_pin_t cs, hal_pin_t dc, hal_pin_t rst, uint8_t x_off, uint8_t y_off) {
	static const uint8_t frm[] = {0x01, 0x2C, 0x2D};
	static const uint8_t frm3[] = {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D};
	static const uint8_t pw1[] = {0xA2, 0x02, 0x84};
	static const uint8_t pw3[] = {0x0A, 0x00};
	static const uint8_t pw4[] = {0x8A, 0x2A};
	static const uint8_t pw5[] = {0x8A, 0xEE};
	static const uint8_t gamp[] = {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D, 0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10};
	static const uint8_t gamn[] = {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10};
	uint8_t v;

	d->spi_bus = spi_bus;
	d->cs = cs;
	d->dc = dc;
	d->rst = rst;
	d->x_off = x_off;
	d->y_off = y_off;
	hal_gpio_config(cs, HAL_GPIO_OUT);
	hal_gpio_config(dc, HAL_GPIO_OUT);
	hal_gpio_write(cs, 1);
	if (rst != HAL_PIN_NONE) {
		hal_gpio_config(rst, HAL_GPIO_OUT);
		hal_gpio_write(rst, 0);
		hal_delay_ms(10);
		hal_gpio_write(rst, 1);
		hal_delay_ms(120);
	}
	if (cmd(d, 0x01, NULL, 0) != 0) return -1;	/* SWRESET */
	hal_delay_ms(150);
	cmd(d, 0x11, NULL, 0);				/* SLPOUT */
	hal_delay_ms(120);
	cmd(d, 0xB1, frm, 3);
	cmd(d, 0xB2, frm, 3);
	cmd(d, 0xB3, frm3, 6);
	v = 0x07;
	cmd(d, 0xB4, &v, 1);
	cmd(d, 0xC0, pw1, 3);
	v = 0xC5;
	cmd(d, 0xC1, &v, 1);
	cmd(d, 0xC2, pw3, 2);
	cmd(d, 0xC3, pw4, 2);
	cmd(d, 0xC4, pw5, 2);
	v = 0x0E;
	cmd(d, 0xC5, &v, 1);
	cmd(d, 0x21, NULL, 0);				/* INVON (paneles 160x80) */
	v = 0x68;					/* MADCTL: apaisado, BGR */
	cmd(d, 0x36, &v, 1);
	v = 0x05;					/* COLMOD: RGB565 */
	cmd(d, 0x3A, &v, 1);
	cmd(d, 0xE0, gamp, 16);
	cmd(d, 0xE1, gamn, 16);
	cmd(d, 0x13, NULL, 0);				/* NORON */
	hal_delay_ms(10);
	if (cmd(d, 0x29, NULL, 0) != 0) return -1;	/* DISPON */
	hal_delay_ms(10);
	return st7735_fill_rect(d, 0, 0, ST7735_W, ST7735_H, ST7735_BLACK);
}

static int window(st7735_t *d, int x, int y, int w, int h) {
	uint8_t a[4];
	uint16_t x0 = (uint16_t)(x + d->x_off), x1 = (uint16_t)(x + w - 1 + d->x_off);
	uint16_t y0 = (uint16_t)(y + d->y_off), y1 = (uint16_t)(y + h - 1 + d->y_off);

	a[0] = (uint8_t)(x0 >> 8); a[1] = (uint8_t)x0; a[2] = (uint8_t)(x1 >> 8); a[3] = (uint8_t)x1;
	if (cmd(d, 0x2A, a, 4) != 0) return -1;
	a[0] = (uint8_t)(y0 >> 8); a[1] = (uint8_t)y0; a[2] = (uint8_t)(y1 >> 8); a[3] = (uint8_t)y1;
	if (cmd(d, 0x2B, a, 4) != 0) return -1;
	return cmd(d, 0x2C, NULL, 0);
}

static int push_pixels(st7735_t *d, const uint8_t *buf, uint32_t bytes) {
	int r;

	hal_gpio_write(d->cs, 0);
	hal_gpio_write(d->dc, 1);
	r = hal_spi_transfer(d->spi_bus, buf, NULL, (uint16_t)bytes);
	hal_gpio_write(d->cs, 1);
	return r;
}

int st7735_fill_rect(st7735_t *d, int x, int y, int w, int h, uint16_t color) {
	uint8_t line[ST7735_W * 2];
	int i, j;

	if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > ST7735_W || y + h > ST7735_H) return -1;
	for (i = 0; i < w; i++) {
		line[2 * i] = (uint8_t)(color >> 8);
		line[2 * i + 1] = (uint8_t)color;
	}
	if (window(d, x, y, w, h) != 0) return -1;
	for (j = 0; j < h; j++) {
		if (push_pixels(d, line, (uint32_t)w * 2U) != 0) return -1;
	}
	return 0;
}

int st7735_text(st7735_t *d, int x, int y, const char *s, int scale, uint16_t fg, uint16_t bg) {
	uint8_t px[24 * 32 * 2];	/* celda 6x8 con escala <= 4 */
	int cw, ch, c, r, sx, sy, k, col;
	const uint8_t *gl;

	if (scale < 1) scale = 1;
	if (scale > 4) scale = 4;
	cw = 6 * scale;
	ch = 8 * scale;
	for (; *s != 0; s++) {
		if (x + cw > ST7735_W || y + ch > ST7735_H) break;
		gl = gfx_font5x7(*s);
		k = 0;
		for (r = 0; r < ch; r++) {
			for (c = 0; c < cw; c++) {
				col = c / scale;
				sy = r / scale;
				sx = (col < 5 && sy < 7) ? ((gl[col] >> sy) & 1) : 0;
				px[k++] = (uint8_t)((sx ? fg : bg) >> 8);
				px[k++] = (uint8_t)(sx ? fg : bg);
			}
		}
		if (window(d, x, y, cw, ch) != 0 || push_pixels(d, px, (uint32_t)k) != 0) return -1;
		x += cw;
	}
	return x;
}
