#include "host.h"
#include "app.h"
#include "board.h"
#include "input.h"
#include <stdio.h>

static const rgb_t rgbd = RGB_INIT;
static hal_pin_t segp[8] = SEG_PINS, digp[2] = DIGIT_PINS;
static uint8_t latest[2];
static int both_on;

static void sample(uint32_t t) {
	(void)t;
	int on = host_pin(digp[0]) + host_pin(digp[1]);
	if (on > 1) both_on++;			/* nunca debe haber dos digitos a la vez */
	for (int d = 0; d < 2; d++) {
		if (host_pin(digp[d])) {
			uint8_t v = 0;
			for (int s = 0; s < 8; s++) v |= (uint8_t)(host_pin(segp[s]) << s);
			latest[d] = v;
		}
	}
}

static const uint8_t font[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static int decode(uint8_t v) {
	for (int i = 0; i < 10; i++) if ((v & 0x7F) == font[i]) return i;
	return -1;
}

static void show(const char *what) {
	printf("%-22s -> display = %d%d  (patrones %02X %02X)  RGB=%d%d%d\n", what, decode(latest[0]), decode(latest[1]), latest[0], latest[1],
		host_pin(rgbd.c[0].pin), host_pin(rgbd.c[1].pin), host_pin(rgbd.c[2].pin));
}

int main(void) {
	int bad = 0;
	host_on_ms = sample;
	host_pin_set(ENC_A, 1); host_pin_set(ENC_B, 1); host_pin_set(ENC_SW, 1);
	host_adc[POT_PIN] = 2048;	/* 50 % */
	host_adc[LDR_PIN] = 410;	/* 10 % */
	app_init();
	for (int i = 0; i < 1500; i++) { host_advance(1); app_poll(); }
	show("modo pot, ADC 2048");
	if (decode(latest[0]) != 5 || decode(latest[1]) != 0) bad++;
	host_adc[POT_PIN] = 4095;
	for (int i = 0; i < 400; i++) { host_advance(1); app_poll(); }
	show("pot a fondo (99 max)");
	if (decode(latest[0]) != 9 || decode(latest[1]) != 9) bad++;
	/* un paso de encoder horario */
	{
		static const int seq[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
		for (int i = 0; i < 4; i++) { host_pin_set(ENC_A, seq[i][0]); host_pin_set(ENC_B, seq[i][1]); host_advance(2); app_poll(); }
	}
	for (int i = 0; i < 400; i++) { host_advance(1); app_poll(); }
	show("modo LDR (10 %)");
	if (decode(latest[0]) != 1 || decode(latest[1]) != 0) bad++;
	printf("ambos digitos a la vez: %d veces\n", both_on);
	return (bad || both_on) ? 1 : 0;
}
