#include "app.h"
#include "board.h"
#include "console.h"
#include "input.h"
#include "led.h"
#include "sensors.h"
#include "spi_bus.h"
#include "display/st7565r.h"
#include "display/ssd1306.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TICK_MS		500U
#define SLIDE_TICKS	5U		/* 2.5 s por diapositiva de bienvenida */
#define LINE_MAX_PX	128

typedef enum {
	PG_INTRO,
	PG_INA226,
	PG_LM75B,
	PG_HTU31D,
	PG_MS5607,
	PG_LTC2959,
	PG_MS1S1,
	PG_BH1750,
	PG_ADXL,
	PG_ENCODER,
	PG_COUNT
} page_t;

/* lineas 0 y 1: lo que cabe en el LCD 128x32; las cuatro: OLED 128x64 */
typedef struct {
	char l[4][40];
} view_t;

static const char *const welcome_text[] = {
	"Bienvenido joven Padawan al emulador de STM32",
	"Si! Ejecuta firmwares reales en tu navegador!",
	"Aqui hay sensores emulados. Gira el encoder o usa el joystick arriba y abajo para ver cada uno",
};
#define WELCOME_TEXTS	(sizeof(welcome_text) / sizeof(welcome_text[0]))
#define MAX_SLIDES	16

static const char *const page_name[PG_COUNT] = {"", "INA226", "LM75B", "HTU31D", "MS5607", "LTC2959", "MS1S1", "BH1750", "ADXL34x", "Encoder"};
static const uint8_t page_rgb[PG_COUNT] = {0, RGB_R | RGB_G, RGB_G | RGB_B, RGB_G, RGB_B, RGB_R, RGB_R | RGB_B, RGB_R | RGB_G | RGB_B, RGB_R | RGB_G, RGB_G | RGB_B};

static const led_t leds[LED_COUNT] = LED_INIT;
static const rgb_t rgb = RGB_INIT;
static const spi_cfg_t lcd_spi = {LCD_SPI_BUS, LCD_SCK, HAL_PIN_NONE, LCD_MOSI, 10000000, 3};

static keyq_t keys;
static joystick_t joy = {JOY_PINS, JOY_ACTIVE_HIGH};
static encoder_t enc = {ENC_A, ENC_B, ENC_SW, ENC_ACTIVE_HIGH};

static st7565r_t lcd_drv;
static ssd1306_t oled_drv;
static mono_display_t lcd, oled;
static uint8_t lcd_buf[GFX_BUF_SIZE(128, 32)];
static uint8_t oled_buf[GFX_BUF_SIZE(128, 64)];

static page_t page = PG_INTRO;
static uint8_t welcome = 1;
static uint8_t slide;
static view_t slides[MAX_SLIDES];
static uint8_t slide_count;
static uint8_t led_idx = LED_COUNT - 1;	/* el primer paso enciende el primero */
static int8_t led_dir = 1;
static int32_t enc_count;
static uint32_t enc_pushes;
static uint32_t next_tick, ticks;

static void tick_1ms(void) {
	joystick_tick(&joy, &keys);
	encoder_tick(&enc, &keys);
}

static void fmt_fixed(char *dst, size_t n, int32_t v, int dec) {
	static const int32_t pow10[] = {1, 10, 100, 1000, 10000, 100000, 1000000};
	int32_t a = (v < 0) ? -v : v;

	if (dec == 0) {
		snprintf(dst, n, "%ld", (long)v);
	} else {
		snprintf(dst, n, "%s%ld.%0*ld", (v < 0) ? "-" : "", (long)(a / pow10[dec]), dec, (long)(a % pow10[dec]));
	}
}

/* trocea el texto en diapositivas de 2 lineas por palabras */
static void make_slides(void) {
	size_t t;
	char line[40], word[24], cand[72];
	const char *p;
	uint8_t row, wl;
	view_t *v = NULL;

	slide_count = 0;
	for (t = 0; t < WELCOME_TEXTS; t++) {
		p = welcome_text[t];
		row = 0;
		line[0] = 0;
		v = NULL;
		for (;;) {
			wl = 0;
			while (*p == 32) p++;
			while (*p != 0 && *p != 32 && wl < sizeof(word) - 1) word[wl++] = *p++;
			word[wl] = 0;
			if (wl == 0) break;
			snprintf(cand, sizeof(cand), "%s%s%s", line, line[0] ? " " : "", word);
			if (gfx_width_arial12(cand) <= LINE_MAX_PX || line[0] == 0) {
				snprintf(line, sizeof(line), "%.39s", cand);
				continue;
			}
			if (v == NULL) {
				if (slide_count >= MAX_SLIDES) return;
				v = &slides[slide_count++];
				memset(v, 0, sizeof(*v));
			}
			snprintf(v->l[row++], sizeof(v->l[0]), "%s", line);
			if (row == 2) {
				row = 0;
				v = NULL;
			}
			snprintf(line, sizeof(line), "%s", word);
		}
		if (line[0] != 0) {
			if (v == NULL) {
				if (slide_count >= MAX_SLIDES) return;
				v = &slides[slide_count++];
				memset(v, 0, sizeof(*v));
			}
			snprintf(v->l[row], sizeof(v->l[0]), "%s", line);
		}
	}
}

static void draw(mono_display_t *d, const view_t *v, int lines) {
	int i;

	gfx_clear(&d->fb, 0);
	for (i = 0; i < lines; i++) gfx_text_arial12(&d->fb, 0, i * 16, v->l[i]);
	mono_display_flush(d);
}

static void show(const view_t *v) {
	if (spi_bus_use(&lcd_spi) == 0) draw(&lcd, v, 2);
	if (sens.oled) draw(&oled, v, 4);
}

static void title(view_t *v) {
	snprintf(v->l[0], sizeof(v->l[0]), "%s %d/%d", page_name[page], (int)page, (int)(PG_COUNT - 1));
}

static void missing(view_t *v, const char *where) {
	snprintf(v->l[1], sizeof(v->l[1]), "No detectado");
	snprintf(v->l[2], sizeof(v->l[2]), "%s", where);
	snprintf(v->l[3], sizeof(v->l[3]), "Mira la consola");
}

static void build_view(view_t *v) {
	char a[16], b[16], c[16];
	int32_t x, y, z, w;

	memset(v, 0, sizeof(*v));
	title(v);
	snprintf(v->l[3], sizeof(v->l[3]), "Gira / joy: cambiar");
	switch (page) {
	case PG_INTRO:
		snprintf(v->l[0], sizeof(v->l[0]), "Gira el encoder o");
		snprintf(v->l[1], sizeof(v->l[1]), "joy arriba/abajo");
		snprintf(v->l[2], sizeof(v->l[2]), "para cambiar de");
		snprintf(v->l[3], sizeof(v->l[3]), "sensor. Centro=inicio");
		break;
	case PG_INA226:
		if (sensors_ina226(&x, &y) != 0) {
			missing(v, "I2C 0x40");
			break;
		}
		fmt_fixed(a, sizeof(a), x, 3);
		fmt_fixed(b, sizeof(b), y, 1);
		fmt_fixed(c, sizeof(c), (int32_t)((int64_t)x * y / 10000), 3);
		snprintf(v->l[1], sizeof(v->l[1]), "%s V %s mA", a, b);
		snprintf(v->l[2], sizeof(v->l[2]), "P: %s W", c);
		console_printf("INA226: %s V, %s mA\r\n", a, b);
		break;
	case PG_LM75B:
		if (sensors_lm75b(&x) != 0) {
			missing(v, "I2C 0x48");
			break;
		}
		fmt_fixed(a, sizeof(a), x, 3);
		snprintf(v->l[1], sizeof(v->l[1]), "%s C", a);
		snprintf(v->l[2], sizeof(v->l[2]), "Resolucion 0.125 C");
		console_printf("LM75B: %s C\r\n", a);
		break;
	case PG_HTU31D:
		if (sensors_htu31d(&x, &y) != 0) {
			missing(v, "I2C 0x40/0x41");
			break;
		}
		fmt_fixed(a, sizeof(a), x / 100, 1);
		fmt_fixed(b, sizeof(b), y / 100, 1);
		snprintf(v->l[1], sizeof(v->l[1]), "%s C %s %%", a, b);
		snprintf(v->l[2], sizeof(v->l[2]), "Temp y humedad, CRC ok");
		console_printf("HTU31D: %s C, %s %%RH\r\n", a, b);
		break;
	case PG_MS5607:
		if (sensors_ms5607(&x, &y) != 0) {
			missing(v, "I2C 0x76/0x77");
			break;
		}
		fmt_fixed(a, sizeof(a), y / 10, 1);
		fmt_fixed(b, sizeof(b), x, 2);
		z = (int32_t)lroundf(44330.0f * (1.0f - powf((float)y / 101325.0f, 0.1903f)));
		snprintf(v->l[1], sizeof(v->l[1]), "%s mbar", a);
		snprintf(v->l[2], sizeof(v->l[2]), "%s C  Alt %ld m", b, (long)z);
		console_printf("MS5607: %s mbar, %s C, altitud %ld m\r\n", a, b, (long)z);
		break;
	case PG_LTC2959:
		if (sensors_ltc2959(&x, &y, &z, &w) != 0) {
			missing(v, "I2C 0x63");
			break;
		}
		fmt_fixed(a, sizeof(a), x / 10, 2);
		fmt_fixed(b, sizeof(b), z, 1);
		fmt_fixed(c, sizeof(c), w / 10, 2);
		snprintf(v->l[1], sizeof(v->l[1]), "%s V %ld mA", a, (long)y);
		snprintf(v->l[2], sizeof(v->l[2]), "Q %s mAh %s C", c, b);
		console_printf("LTC2959: %s V, %ld mA, %s C, Q %s mAh\r\n", a, (long)y, b, c);
		break;
	case PG_MS1S1:
		if (sensors_ms1s1(&x, &y) != 0) {
			missing(v, "SPI");
			break;
		}
		fmt_fixed(a, sizeof(a), x, 1);
		fmt_fixed(b, sizeof(b), y, 1);
		fmt_fixed(c, sizeof(c), x * 689 / 1000, 2);
		snprintf(v->l[1], sizeof(v->l[1]), "%s psi %s C", a, b);
		snprintf(v->l[2], sizeof(v->l[2]), "%s bar", c);
		console_printf("MS1S1: %s psi, %s C\r\n", a, b);
		break;
	case PG_BH1750:
		if (sensors_bh1750(&x) != 0) {
			missing(v, "I2C 0x23");
			break;
		}
		fmt_fixed(a, sizeof(a), x, 1);
		snprintf(v->l[1], sizeof(v->l[1]), "%s lux", a);
		snprintf(v->l[2], sizeof(v->l[2]), "Luz ambiente");
		console_printf("BH1750: %s lx\r\n", a);
		break;
	case PG_ADXL:
		if (sensors_adxl(&x, &y, &z) != 0) {
			missing(v, "I2C 0x53");
			break;
		}
		fmt_fixed(a, sizeof(a), x, 3);
		fmt_fixed(b, sizeof(b), y, 3);
		fmt_fixed(c, sizeof(c), z, 3);
		snprintf(v->l[1], sizeof(v->l[1]), "X %s g", a);
		snprintf(v->l[2], sizeof(v->l[2]), "Y %s Z %s", b, c);
		console_printf("ADXL34x: x=%ld mg, y=%ld mg, z=%ld mg\r\n", (long)x, (long)y, (long)z);
		break;
	case PG_ENCODER:
		snprintf(v->l[1], sizeof(v->l[1]), "Cuenta: %ld", (long)enc_count);
		snprintf(v->l[2], sizeof(v->l[2]), "Pulsador: %lu", (unsigned long)enc_pushes);
		snprintf(v->l[3], sizeof(v->l[3]), "Joy arriba/abajo: salir");
		break;
	default:
		break;
	}
}

static void leds_step(void) {
	uint8_t i;

	led_idx = (uint8_t)((led_idx + LED_COUNT + led_dir) % LED_COUNT);
	for (i = 0; i < LED_COUNT; i++) led_set(&leds[i], i == led_idx);
}

static void refresh(void) {
	view_t v;

	if (welcome) {
		rgb_set(&rgb, RGB_R | RGB_G | RGB_B);
		memset(&v, 0, sizeof(v));
		if (slide < slide_count) memcpy(&v, &slides[slide], sizeof(v));
		snprintf(v.l[3], sizeof(v.l[3]), "Bienvenida %d/%d", (int)slide + 1, (int)slide_count);
		show(&v);
		return;
	}
	rgb_set(&rgb, page_rgb[page]);
	build_view(&v);
	show(&v);
}

static void go(int dir) {
	page = (page_t)((page + PG_COUNT + dir) % PG_COUNT);
	console_printf("[pagina] %s\r\n", (page == PG_INTRO) ? "inicio" : page_name[page]);
}

static void handle_key(key_t key) {
	uint8_t was_welcome = welcome;

	welcome = 0;
	switch (key) {
	case KEY_LEFT:
		led_dir = -1;
		console_printf("LEDs: sentido inverso\r\n");
		break;
	case KEY_RIGHT:
		led_dir = 1;
		console_printf("LEDs: sentido normal\r\n");
		break;
	case KEY_UP:
		go(-1);
		break;
	case KEY_DOWN:
		go(1);
		break;
	case KEY_CENTER:
		page = PG_INTRO;
		break;
	case KEY_ENC_CW:
		if (page == PG_ENCODER) {
			enc_count++;
			console_printf("Encoder: +1 (%ld)\r\n", (long)enc_count);
		} else {
			go(1);
		}
		break;
	case KEY_ENC_CCW:
		if (page == PG_ENCODER) {
			enc_count--;
			console_printf("Encoder: -1 (%ld)\r\n", (long)enc_count);
		} else {
			go(-1);
		}
		break;
	case KEY_ENC_PUSH:
		enc_pushes++;
		console_printf("Encoder: pulsador (%lu)\r\n", (unsigned long)enc_pushes);
		if (page != PG_ENCODER) page = PG_INTRO;
		break;
	default:
		welcome = was_welcome;
		return;
	}
	refresh();
}

void app_init(void) {
	uint8_t i;

	console_init(CON_PORT, CON_TX, CON_RX, 115200);
	console_printf("\r\nDemo %s: LCD/OLED, joystick, encoder, LM75B, INA226, HTU31D, MS5607, LTC2959, MS1S1, BH1750, ADXL34x\r\n", BOARD_NAME);

	for (i = 0; i < LED_COUNT; i++) led_init(&leds[i]);
	rgb_init(&rgb);
	joystick_init(&joy);
	encoder_init(&enc);

	hal_i2c_init(I2C_BUS, I2C_SCL, I2C_SDA, 400000);
	spi_bus_use(&lcd_spi);
	if (st7565r_init(&lcd_drv, LCD_SPI_BUS, LCD_CS, LCD_A0, LCD_RST) != 0) console_printf("[scan] LCD ST7565R: fallo al iniciarlo\r\n");
	st7565r_bind(&lcd, &lcd_drv, lcd_buf);

	sensors_scan();
	if (sens.oled) {
		if (ssd1306_init_i2c(&oled_drv, I2C_BUS, SSD1306_I2C_ADDR) != 0) {
			sens.oled = 0;
			console_printf("[scan] OLED: fallo al iniciarlo\r\n");
		} else {
			ssd1306_bind(&oled, &oled_drv, oled_buf);
		}
	}
	make_slides();

	hal_tick_hook(tick_1ms);
	refresh();
	leds_step();
	next_tick = hal_millis() + TICK_MS;
}

void app_poll(void) {
	key_t k = keyq_get(&keys);

	if (k != KEY_NONE) handle_key(k);
	if ((int32_t)(hal_millis() - next_tick) >= 0) {
		next_tick += TICK_MS;
		ticks++;
		leds_step();
		if (welcome) {
			if (ticks % SLIDE_TICKS == 0) {
				if (++slide >= slide_count) {
					welcome = 0;
					page = PG_INTRO;
				}
				refresh();
			}
		} else if (page != PG_INTRO) {
			refresh();
		}
	}
}
