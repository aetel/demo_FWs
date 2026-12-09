#include "ssd1306.h"

#define I2C_CHUNK 32U	/* datos por transaccion I2C */

static int send_cmds(ssd1306_t *d, const uint8_t *c, uint16_t n) {
	uint8_t frame[40];
	int r;

	if (!d->spi) {
		if (n > sizeof(frame) - 1) return -1;
		frame[0] = 0x00;
		for (r = 0; r < (int)n; r++) frame[1 + r] = c[r];
		return hal_i2c_write(d->bus, d->addr, frame, (uint16_t)(n + 1U));
	}
	hal_gpio_write(d->cs, 0);
	hal_gpio_write(d->dc, 0);
	r = hal_spi_transfer(d->bus, c, NULL, n);
	hal_gpio_write(d->cs, 1);
	return r;
}

static int send_data(ssd1306_t *d, const uint8_t *p, uint16_t n) {
	uint8_t frame[I2C_CHUNK + 1];
	uint16_t i, k;
	int r;

	if (d->spi) {
		hal_gpio_write(d->cs, 0);
		hal_gpio_write(d->dc, 1);
		r = hal_spi_transfer(d->bus, p, NULL, n);
		hal_gpio_write(d->cs, 1);
		return r;
	}
	for (i = 0; i < n; i += I2C_CHUNK) {
		k = (uint16_t)(((uint16_t)(n - i) > I2C_CHUNK) ? I2C_CHUNK : (uint16_t)(n - i));
		frame[0] = 0x40;
		{
			uint16_t j;

			for (j = 0; j < k; j++) frame[1 + j] = p[i + j];
		}
		if (hal_i2c_write(d->bus, d->addr, frame, (uint16_t)(k + 1U)) != 0) return -1;
	}
	return 0;
}

static int init_seq(ssd1306_t *d) {
	static const uint8_t seq[] = {
		0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00,
		0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF
	};

	return send_cmds(d, seq, sizeof(seq));
}

int ssd1306_init_i2c(ssd1306_t *d, uint8_t bus, uint8_t addr7) {
	d->spi = 0;
	d->bus = bus;
	d->addr = addr7;
	return init_seq(d);
}

int ssd1306_init_spi(ssd1306_t *d, uint8_t bus, hal_pin_t cs, hal_pin_t dc, hal_pin_t rst) {
	d->spi = 1;
	d->bus = bus;
	d->cs = cs;
	d->dc = dc;
	d->rst = rst;
	hal_gpio_config(cs, HAL_GPIO_OUT);
	hal_gpio_config(dc, HAL_GPIO_OUT);
	hal_gpio_write(cs, 1);
	if (rst != HAL_PIN_NONE) {
		hal_gpio_config(rst, HAL_GPIO_OUT);
		hal_gpio_write(rst, 0);
		hal_delay_ms(2);
		hal_gpio_write(rst, 1);
		hal_delay_ms(2);
	}
	return init_seq(d);
}

int ssd1306_flush(ssd1306_t *d, const gfx_t *g) {
	static const uint8_t window[] = {0x21, 0, SSD1306_W - 1, 0x22, 0, SSD1306_H / 8 - 1};

	if (send_cmds(d, window, sizeof(window)) != 0) return -1;
	return send_data(d, g->buf, SSD1306_W * SSD1306_H / 8);
}

static int flush_cb(mono_display_t *md) {
	return ssd1306_flush((ssd1306_t *)md->drv, &md->fb);
}

void ssd1306_bind(mono_display_t *md, ssd1306_t *d, uint8_t *buf) {
	md->name = d->spi ? "SSD1306 128x64 SPI" : "SSD1306 128x64 I2C";
	md->fb.buf = buf;
	md->fb.w = SSD1306_W;
	md->fb.h = SSD1306_H;
	md->flush = flush_cb;
	md->drv = d;
	gfx_clear(&md->fb, 0);
}
