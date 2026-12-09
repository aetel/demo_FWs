#include "st7920.h"

#define SYNC_CMD	0xF8
#define SYNC_DATA	0xFA

/* Cada byte viaja como sync + nibble alto + nibble bajo (en la parte alta de cada byte) */
static int wr(st7920_t *d, uint8_t sync, const uint8_t *b, uint16_t n) {
	uint8_t f[3];
	uint16_t i;
	int r = 0;

	hal_gpio_write(d->cs, 1);	/* en el ST7920 serie CS es activo en alto */
	for (i = 0; i < n && r == 0; i++) {
		f[0] = sync;
		f[1] = (uint8_t)(b[i] & 0xF0);
		f[2] = (uint8_t)((b[i] << 4) & 0xF0);
		r = hal_spi_transfer(d->spi_bus, f, NULL, 3);
		hal_delay_us(80);
	}
	hal_gpio_write(d->cs, 0);
	return r;
}

static int cmd(st7920_t *d, uint8_t c) {
	return wr(d, SYNC_CMD, &c, 1);
}

int st7920_init(st7920_t *d, uint8_t spi_bus, hal_pin_t cs, hal_pin_t rst) {
	d->spi_bus = spi_bus;
	d->cs = cs;
	d->rst = rst;
	hal_gpio_config(cs, HAL_GPIO_OUT);
	hal_gpio_write(cs, 0);
	if (rst != HAL_PIN_NONE) {
		hal_gpio_config(rst, HAL_GPIO_OUT);
		hal_gpio_write(rst, 0);
		hal_delay_ms(5);
		hal_gpio_write(rst, 1);
	}
	hal_delay_ms(50);
	if (cmd(d, 0x30) != 0) return -1;	/* function set, 8 bit, basico */
	hal_delay_ms(1);
	if (cmd(d, 0x30) != 0) return -1;
	if (cmd(d, 0x0C) != 0) return -1;	/* display on */
	if (cmd(d, 0x01) != 0) return -1;	/* clear */
	hal_delay_ms(3);
	if (cmd(d, 0x06) != 0) return -1;	/* entry mode */
	if (cmd(d, 0x34) != 0) return -1;	/* extendido */
	if (cmd(d, 0x36) != 0) return -1;	/* grafico on */
	return 0;
}

int st7920_flush(st7920_t *d, const gfx_t *g) {
	uint8_t row[ST7920_W / 8];
	uint8_t y, i, b, bit;
	int x;

	for (y = 0; y < ST7920_H; y++) {
		/* mitad superior: X=0x80 / inferior: X=0x88, Y = fila dentro de la mitad */
		if (cmd(d, (uint8_t)(0x80 | (y & 0x1F))) != 0) return -1;
		if (cmd(d, (uint8_t)((y < 32) ? 0x80 : 0x88)) != 0) return -1;
		for (i = 0; i < ST7920_W / 8; i++) {
			b = 0;
			for (bit = 0; bit < 8; bit++) {
				x = i * 8 + bit;
				b = (uint8_t)((b << 1) | (uint8_t)gfx_get(g, x, y));
			}
			row[i] = b;
		}
		if (wr(d, SYNC_DATA, row, sizeof(row)) != 0) return -1;
	}
	return 0;
}

static int flush_cb(mono_display_t *md) {
	return st7920_flush((st7920_t *)md->drv, &md->fb);
}

void st7920_bind(mono_display_t *md, st7920_t *d, uint8_t *buf) {
	md->name = "ST7920 12864B";
	md->fb.buf = buf;
	md->fb.w = ST7920_W;
	md->fb.h = ST7920_H;
	md->flush = flush_cb;
	md->drv = d;
	gfx_clear(&md->fb, 0);
}
