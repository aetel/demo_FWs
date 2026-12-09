/* Potenciometro + LDR + 2 digitos de 7 segmentos multiplexados (catodo comun, 2 transistores NPN).
 * Encoder: gira = cambia de modo; pulsa = pone a cero el contador. */
#include "app.h"
#include "board.h"
#include "analog.h"
#include "console.h"
#include "input.h"
#include "led.h"
#include "sevenseg.h"
#include <stdio.h>

#define REFRESH_MS	100U
#define PRINT_MS	1000U

typedef enum {
	MODE_POT,		/* potenciometro, 0..99 % */
	MODE_LDR,		/* luz, 0..99 % */
	MODE_COUNT,		/* contador del encoder, 00..99 */
	MODE_POT_HEX,		/* cuentas del ADC / 16 en hexadecimal */
	MODE_N
} mode_t_;

static const char *const mode_name[MODE_N] = {"potenciometro", "LDR", "contador", "potenciometro (hex)"};

static sevenseg_t seg = {SEG_PINS, DIGIT_PINS, 2};
static const rgb_t rgb = RGB_INIT;
static const led_t hb = HEARTBEAT_LED;
static keyq_t keys;
static encoder_t enc = {ENC_A, ENC_B, ENC_SW, ENC_ACTIVE_HIGH};

static mode_t_ mode = MODE_POT;
static int count;
static uint32_t next_refresh, next_print;

static void tick_1ms(void) {
	sevenseg_tick(&seg);
	encoder_tick(&enc, &keys);
}

static void change_mode(int dir) {
	mode = (mode_t_)((mode + MODE_N + dir) % MODE_N);
	console_printf("[modo] %s\r\n", mode_name[mode]);
}

static void handle_key(key_t k) {
	switch (k) {
	case KEY_ENC_CW:
		change_mode(1);
		break;
	case KEY_ENC_CCW:
		change_mode(-1);
		break;
	case KEY_ENC_PUSH:
		count = 0;
		console_printf("[contador] a cero\r\n");
		break;
	default:
		break;
	}
}

static uint8_t color_for(int percent) {
	if (percent < 0) return RGB_R;
	if (percent < 34) return RGB_B;
	if (percent < 67) return RGB_G;
	return RGB_R;
}

static void refresh(void) {
	int pot = analog_read_percent(POT_PIN);
	int ldr = analog_read_percent(LDR_PIN);
	int raw;

	switch (mode) {
	case MODE_POT:
		sevenseg_set_uint(&seg, (uint32_t)(pot < 0 ? 0 : (pot > 99 ? 99 : pot)), 10);
		rgb_set(&rgb, color_for(pot));
		break;
	case MODE_LDR:
		sevenseg_set_uint(&seg, (uint32_t)(ldr < 0 ? 0 : (ldr > 99 ? 99 : ldr)), 10);
		rgb_set(&rgb, color_for(ldr));
		break;
	case MODE_COUNT:
		sevenseg_set_uint(&seg, (uint32_t)count, 10);
		rgb_set(&rgb, RGB_R | RGB_G | RGB_B);
		break;
	case MODE_POT_HEX:
		raw = hal_adc_read(POT_PIN);
		sevenseg_set_uint(&seg, (uint32_t)(raw < 0 ? 0 : raw / 16), 16);
		rgb_set(&rgb, RGB_G | RGB_B);
		break;
	default:
		break;
	}
}

void app_init(void) {
	console_init(CON_PORT, CON_TX, CON_RX, 115200);
	console_printf("\r\nDemo analogica %s: potenciometro, LDR y 2 digitos de 7 segmentos\r\n", BOARD_NAME);
	console_printf("Gira el encoder para cambiar de modo, pulsalo para poner el contador a cero\r\n");

	analog_init(POT_PIN);
	analog_init(LDR_PIN);
	led_init(&hb);
	rgb_init(&rgb);
	encoder_init(&enc);
	sevenseg_init(&seg);
	sevenseg_set_text(&seg, "--");

	hal_tick_hook(tick_1ms);
	next_refresh = hal_millis();
	next_print = next_refresh;
}

void app_poll(void) {
	key_t k = keyq_get(&keys);
	uint32_t now = hal_millis();

	if (k != KEY_NONE) {
		handle_key(k);
		if (mode == MODE_COUNT && (k == KEY_ENC_CW || k == KEY_ENC_CCW)) next_refresh = now;
	}
	if ((int32_t)(now - next_refresh) >= 0) {
		next_refresh += REFRESH_MS;
		led_toggle(&hb);
		if (mode == MODE_COUNT) count = (count + 1) % 100;
		refresh();
	}
	if ((int32_t)(now - next_print) >= 0) {
		next_print += PRINT_MS;
		console_printf("pot %d mV (%d %%)  LDR %d mV (%d %%)  modo %s\r\n", analog_read_mv(POT_PIN),
			analog_read_percent(POT_PIN), analog_read_mv(LDR_PIN), analog_read_percent(LDR_PIN), mode_name[mode]);
	}
}
