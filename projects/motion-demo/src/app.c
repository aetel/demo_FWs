/* Nivel de burbuja con un ADXL34x (I2C) y un OLED SSD1306 128x64 (I2C, opcional).
 * RGB: verde = plano; rojo/azul = inclinado en X; amarillo/cian = inclinado en Y. */
#include "app.h"
#include "board.h"
#include "adxl34x.h"
#include "bh1750.h"
#include "console.h"
#include "led.h"
#include "display/ssd1306.h"
#include <stdio.h>

#define FRAME_MS	100U
#define LEVEL_MG	100	/* margen para considerarlo plano */

static adxl34x_t adxl;
static ssd1306_t oled_drv;
static mono_display_t oled;
static uint8_t oled_buf[GFX_BUF_SIZE(128, 64)];
static uint8_t have_adxl, have_oled, have_bh;
static const i2c_dev_t bh_dev = {I2C_BUS, BH1750_ADDR_LOW};
static const rgb_t rgb = RGB_INIT;
static uint32_t next_frame, frames;

static void fmt_mg(char *dst, size_t n, int32_t mg) {
	int32_t a = (mg < 0) ? -mg : mg;

	snprintf(dst, n, "%s%ld.%03ld", (mg < 0) ? "-" : "+", (long)(a / 1000), (long)(a % 1000));
}

static int clampi(int v, int lo, int hi) {
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static void draw(int32_t x, int32_t y, int32_t z, int32_t lux_x10) {
	gfx_t *g = &oled.fb;
	char a[12], b[12], c[12], s[24];
	int bx, by;

	fmt_mg(a, sizeof(a), x);
	fmt_mg(b, sizeof(b), y);
	fmt_mg(c, sizeof(c), z);
	gfx_clear(g, 0);
	snprintf(s, sizeof(s), "X %s g", a);
	gfx_text5x7(g, 0, 0, s, 1);
	snprintf(s, sizeof(s), "Y %s g", b);
	gfx_text5x7(g, 0, 10, s, 1);
	snprintf(s, sizeof(s), "Z %s g", c);
	gfx_text5x7(g, 0, 20, s, 1);
	if (have_bh) {
		snprintf(s, sizeof(s), "%ld lx", (long)(lux_x10 / 10));
		gfx_text5x7(g, 0, 34, s, 1);
	}
	/* burbuja: cuadro de 56x56 a la derecha; 1 g = media anchura */
	gfx_rect(g, 70, 4, 56, 56, 0, 1);
	gfx_line(g, 70 + 28, 4, 70 + 28, 59, 1);
	gfx_line(g, 70, 4 + 28, 125, 4 + 28, 1);
	bx = 70 + 28 + clampi((int)(x * 26 / 1000), -26, 26);
	by = 4 + 28 - clampi((int)(y * 26 / 1000), -26, 26);
	gfx_rect(g, bx - 3, by - 3, 7, 7, 1, 1);
	mono_display_flush(&oled);
}

static uint8_t color_for(int32_t x, int32_t y) {
	if (x > LEVEL_MG) return RGB_R;
	if (x < -LEVEL_MG) return RGB_B;
	if (y > LEVEL_MG) return RGB_R | RGB_G;
	if (y < -LEVEL_MG) return RGB_G | RGB_B;
	return RGB_G;
}

void app_init(void) {
	console_init(CON_PORT, CON_TX, CON_RX, 115200);
	console_printf("\r\nDemo de movimiento %s: ADXL34x + SSD1306\r\n", BOARD_NAME);
	rgb_init(&rgb);
	hal_i2c_init(I2C_BUS, I2C_SCL, I2C_SDA, 400000);

	adxl34x_attach_i2c(&adxl, I2C_BUS, ADXL34X_ADDR_ALT_LOW);
	have_adxl = (adxl34x_init(&adxl) == 0);
	if (!have_adxl) {
		adxl34x_attach_i2c(&adxl, I2C_BUS, ADXL34X_ADDR_ALT_HIGH);
		have_adxl = (adxl34x_init(&adxl) == 0);
	}
	have_oled = (ssd1306_init_i2c(&oled_drv, I2C_BUS, SSD1306_I2C_ADDR) == 0);
	if (have_oled) ssd1306_bind(&oled, &oled_drv, oled_buf);
	have_bh = (bh1750_init(&bh_dev) == 0);
	console_printf("ADXL34x %s, SSD1306 %s, BH1750 %s\r\n", have_adxl ? "ok" : "NO", have_oled ? "ok" : "NO", have_bh ? "ok" : "NO");
	next_frame = hal_millis();
}

void app_poll(void) {
	int32_t x = 0, y = 0, z = 0, lux = 0;

	if ((int32_t)(hal_millis() - next_frame) < 0) return;
	next_frame += FRAME_MS;
	if (!have_adxl || adxl34x_read_mg(&adxl, &x, &y, &z) != 0) {
		rgb_set(&rgb, RGB_R | RGB_B);
		return;
	}
	if (have_bh) bh1750_read_lux_x10(&bh_dev, &lux);
	rgb_set(&rgb, color_for(x, y));
	if (have_oled) draw(x, y, z, lux);
	if (++frames % 10U == 0) console_printf("x=%ld mg y=%ld mg z=%ld mg\r\n", (long)x, (long)y, (long)z);
}
