/* Prueba todas las pantallas a la vez con los mismos graficos:
 * ST7565R 128x32 (SPI), 12864B ST7920 (SPI serie), SSD1306 128x64 (I2C y SPI) y TFT ST7735 160x80 (SPI).
 * El encoder cambia de pagina; si no se toca, las paginas rotan solas. */
#include "app.h"
#include "board.h"
#include "console.h"
#include "input.h"
#include "led.h"
#include "spi_bus.h"
#include "display/st7565r.h"
#include "display/st7920.h"
#include "display/ssd1306.h"
#include "display/st7735.h"
#include <stdio.h>
#include <string.h>

#define FRAME_MS	500U
#define AUTO_PAGE_MS	4000U

typedef enum {
	PG_TEXT,
	PG_GRAPH,
	PG_N
} page_t;

static const spi_cfg_t cfg_lcd = {LCD_SPI_BUS, SPI1_SCK, HAL_PIN_NONE, SPI1_MOSI, 10000000, 3};
static const spi_cfg_t cfg_oled_spi = {LCD_SPI_BUS, SPI1_SCK, HAL_PIN_NONE, SPI1_MOSI, 8000000, 3};
static const spi_cfg_t cfg_tft = {LCD_SPI_BUS, SPI1_SCK, HAL_PIN_NONE, SPI1_MOSI, 10000000, 3};
static const spi_cfg_t cfg_7920 = {ST7920_SPI_BUS, ST7920_SCK, HAL_PIN_NONE, ST7920_MOSI, 500000, 3};

static st7565r_t lcd_drv;
static st7920_t glcd_drv;
static ssd1306_t oi2c_drv, ospi_drv;
static st7735_t tft;
static mono_display_t lcd, glcd, oled_i2c, oled_spi;
static uint8_t buf_lcd[GFX_BUF_SIZE(128, 32)];
static uint8_t buf_glcd[GFX_BUF_SIZE(128, 64)];
static uint8_t buf_oi2c[GFX_BUF_SIZE(128, 64)];
static uint8_t buf_ospi[GFX_BUF_SIZE(128, 64)];
static uint8_t ok_lcd, ok_glcd, ok_oi2c, ok_ospi, ok_tft;

static keyq_t keys;
static encoder_t enc = {ENC_A, ENC_B, ENC_SW, ENC_ACTIVE_HIGH};
static const led_t hb = HEARTBEAT_LED;

static page_t page = PG_TEXT;
static uint32_t frame, next_frame, next_page;

static void tick_1ms(void) {
	encoder_tick(&enc, &keys);
}

/* onda triangular entera 0..h-1 con periodo p (sin libm) */
static int tri(int x, int p, int h) {
	int m = x % p, half = p / 2;

	if (m > half) m = p - m;
	return m * (h - 1) / half;
}

static void draw_mono(mono_display_t *d) {
	gfx_t *g = &d->fb;
	char s[24];
	int x, bar = (int)(frame * 7U % 101U);

	gfx_clear(g, 0);
	if (page == PG_TEXT) {
		if (g->h >= 64) {
			gfx_text5x7(g, 0, 0, d->name, 1);
			gfx_text_arial12(g, 0, 12, "Hola AETEL!");
			snprintf(s, sizeof(s), "frame %lu", (unsigned long)frame);
			gfx_text5x7(g, 0, 30, s, 1);
			gfx_text5x7(g, 0, 42, "ABC xyz 0123456789", 1);
			gfx_bar(g, 0, 54, 128, 10, bar);
		} else {
			gfx_text_arial12(g, 0, 0, "Hola AETEL!");
			gfx_bar(g, 0, 18, 128, 12, bar);
		}
	} else {
		gfx_rect(g, 0, 0, g->w, g->h, 0, 1);
		for (x = 1; x < g->w - 1; x++) {
			gfx_pixel(g, x, 1 + tri(x + (int)frame * 4, 64, g->h - 2), 1);
		}
		gfx_line(g, 0, 0, g->w - 1, g->h - 1, 1);
		gfx_line(g, 0, g->h - 1, g->w - 1, 0, 1);
	}
	mono_display_flush(d);
}

static void draw_tft(void) {
	static const uint16_t colors[6] = {ST7735_RED, ST7735_GREEN, ST7735_BLUE, ST7735_YELLOW, ST7735_CYAN, ST7735_WHITE};
	char s[24];
	int i, x;

	if (page == PG_TEXT) {
		st7735_text(&tft, 0, 0, "ST7735 160x80", 2, ST7735_WHITE, ST7735_BLACK);
		st7735_text(&tft, 0, 20, "Hola AETEL!", 2, ST7735_YELLOW, ST7735_BLACK);
		snprintf(s, sizeof(s), "frame %lu   ", (unsigned long)frame);
		st7735_text(&tft, 0, 42, s, 1, ST7735_CYAN, ST7735_BLACK);
		for (i = 0; i < 6; i++) st7735_fill_rect(&tft, i * 26, 56, 26, 24, colors[i]);
	} else {
		x = tri((int)frame * 8, 280, 140);
		st7735_fill_rect(&tft, 0, 0, ST7735_W, ST7735_H, ST7735_BLACK);
		st7735_fill_rect(&tft, x, 20, 20, 40, colors[frame % 6U]);
	}
}

void app_init(void) {
	console_init(CON_PORT, CON_TX, CON_RX, 115200);
	console_printf("\r\nDemo de pantallas %s\r\n", BOARD_NAME);
	led_init(&hb);
	encoder_init(&enc);
	hal_i2c_init(I2C_BUS, I2C_SCL, I2C_SDA, 400000);

	spi_bus_use(&cfg_lcd);
	ok_lcd = (st7565r_init(&lcd_drv, LCD_SPI_BUS, LCD_CS, LCD_A0, LCD_RST) == 0);
	st7565r_bind(&lcd, &lcd_drv, buf_lcd);
	spi_bus_use(&cfg_oled_spi);
	ok_ospi = (ssd1306_init_spi(&ospi_drv, LCD_SPI_BUS, OLED_CS, OLED_DC, OLED_RST) == 0);
	ssd1306_bind(&oled_spi, &ospi_drv, buf_ospi);
	spi_bus_use(&cfg_tft);
	ok_tft = (st7735_init(&tft, LCD_SPI_BUS, TFT_CS, TFT_DC, TFT_RST, TFT_X_OFF, TFT_Y_OFF) == 0);
	spi_bus_use(&cfg_7920);
	ok_glcd = (st7920_init(&glcd_drv, ST7920_SPI_BUS, ST7920_CS, ST7920_RST) == 0);
	st7920_bind(&glcd, &glcd_drv, buf_glcd);
	ok_oi2c = (ssd1306_init_i2c(&oi2c_drv, I2C_BUS, SSD1306_I2C_ADDR) == 0);
	ssd1306_bind(&oled_i2c, &oi2c_drv, buf_oi2c);

	console_printf("ST7565R %s, ST7920 %s, SSD1306 I2C %s, SSD1306 SPI %s, ST7735 %s\r\n", ok_lcd ? "ok" : "NO", ok_glcd ? "ok" : "NO",
		ok_oi2c ? "ok" : "NO", ok_ospi ? "ok" : "NO", ok_tft ? "ok" : "NO");
	hal_tick_hook(tick_1ms);
	next_frame = hal_millis();
	next_page = next_frame + AUTO_PAGE_MS;
}

static void render(void) {
	if (ok_lcd) { spi_bus_use(&cfg_lcd); draw_mono(&lcd); }
	if (ok_ospi) { spi_bus_use(&cfg_oled_spi); draw_mono(&oled_spi); }
	if (ok_tft) { spi_bus_use(&cfg_tft); draw_tft(); }
	if (ok_glcd) { spi_bus_use(&cfg_7920); draw_mono(&glcd); }
	if (ok_oi2c) draw_mono(&oled_i2c);
}

void app_poll(void) {
	key_t k = keyq_get(&keys);
	uint32_t now = hal_millis();

	if (k == KEY_ENC_CW || k == KEY_ENC_CCW) {
		page = (page_t)((page + PG_N + (k == KEY_ENC_CW ? 1 : -1)) % PG_N);
		next_page = now + 4U * AUTO_PAGE_MS;
		next_frame = now;
		console_printf("[pagina] %d\r\n", (int)page);
	}
	if ((int32_t)(now - next_page) >= 0) {
		next_page = now + AUTO_PAGE_MS;
		page = (page_t)((page + 1) % PG_N);
	}
	if ((int32_t)(now - next_frame) >= 0) {
		next_frame = now + FRAME_MS;
		frame++;
		led_toggle(&hb);
		render();
	}
}
