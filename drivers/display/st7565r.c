#include "st7565r.h"

static int wr(st7565r_t *d, const uint8_t *b, uint16_t n, int data) {
	int r;

	hal_gpio_write(d->cs, 0);
	hal_gpio_write(d->a0, data ? 1 : 0);
	r = hal_spi_transfer(d->spi_bus, b, NULL, n);
	hal_gpio_write(d->cs, 1);
	return r;
}

static int cmd(st7565r_t *d, uint8_t c) {
	return wr(d, &c, 1, 0);
}

int st7565r_init(st7565r_t *d, uint8_t spi_bus, hal_pin_t cs, hal_pin_t a0, hal_pin_t rst) {
	static const uint8_t seq[] = {
		0xAE,	/* display off */
		0xA2,	/* bias 1/9 */
		0xA0,	/* RAM normal */
		0xC8,	/* COM normal */
		0x22,	/* resistor ratio 2 */
		0x2F,	/* power on */
		0x40,	/* start line 0 */
		0xAF,	/* display on */
		0x81, 0x17,	/* contraste */
		0xA4,	/* all points normal */
		0xA6	/* no invertido */
	};
	uint8_t i;

	d->spi_bus = spi_bus;
	d->cs = cs;
	d->a0 = a0;
	d->rst = rst;
	hal_gpio_config(cs, HAL_GPIO_OUT);
	hal_gpio_config(a0, HAL_GPIO_OUT);
	hal_gpio_write(cs, 1);
	hal_gpio_write(a0, 1);
	if (rst != HAL_PIN_NONE) {
		hal_gpio_config(rst, HAL_GPIO_OUT);
		hal_gpio_write(rst, 0);
		hal_delay_ms(2);
		hal_gpio_write(rst, 1);
		hal_delay_ms(2);
	}
	for (i = 0; i < sizeof(seq); i++) {
		if (cmd(d, seq[i]) != 0) return -1;
	}
	return 0;
}

int st7565r_flush(st7565r_t *d, const gfx_t *g) {
	uint8_t p;

	for (p = 0; p < ST7565R_H / 8; p++) {
		if (cmd(d, 0x00) != 0 || cmd(d, 0x10) != 0 || cmd(d, (uint8_t)(0xB0 | p)) != 0) return -1;
		if (wr(d, &g->buf[p * ST7565R_W], ST7565R_W, 1) != 0) return -1;
	}
	return 0;
}

static int flush_cb(mono_display_t *md) {
	return st7565r_flush((st7565r_t *)md->drv, &md->fb);
}

void st7565r_bind(mono_display_t *md, st7565r_t *d, uint8_t *buf) {
	md->name = "ST7565R 128x32";
	md->fb.buf = buf;
	md->fb.w = ST7565R_W;
	md->fb.h = ST7565R_H;
	md->flush = flush_cb;
	md->drv = d;
	gfx_clear(&md->fb, 0);
}
