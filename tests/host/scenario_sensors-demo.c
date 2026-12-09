#include "host.h"
#include "app.h"
#include "board.h"
#include "input.h"
#include <stdio.h>
#include <string.h>

extern uint8_t lcd_ram[4][128];

static hal_pin_t jp[5] = JOY_PINS;

static void press(int i) { host_pin_set(jp[i], 1); host_advance(60); host_pin_set(jp[i], 0); host_advance(60); }
static void enc(int cw) {
	/* (A,B): 11 -> 01 -> 00 -> 10 -> 11 es horario */
	static const int cwseq[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}}, ccwseq[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};
	for (int i = 0; i < 4; i++) {
		const int *s = cw ? cwseq[i] : ccwseq[i];
		host_pin_set(ENC_A, s[0]);
		host_pin_set(ENC_B, s[1]);
		host_advance(2);
	}
	host_advance(20);
}

int main(void) {
	host_cs_lcd = LCD_CS; host_a0_lcd = LCD_A0; host_cs_ms1s1 = MS1S1_CS;
	host_pin_set(ENC_A, 1); host_pin_set(ENC_B, 1); host_pin_set(ENC_SW, 1);
	app_init();
	extern uint32_t last_spi_hz;
	printf("spi inits=%d, ultimo hz=%lu\n", spi_inits, (unsigned long)last_spi_hz);
	for (int step = 0; step < 14; step++) {
		host_advance(1000);
		for (int k = 0; k < 1000; k += 100) { app_poll(); host_advance(100); }
		if (step == 3) press(1);			/* abajo: INA226 */
		if (step == 5) { enc(1); enc(1); enc(1); }	/* encoder: 3 paginas mas */
		if (step == 7) { enc(1); enc(1); enc(1); enc(1); }
		if (step == 9) { enc(0); }
		if (step == 10) press(2);			/* izquierda: leds inversos */
		if (step == 11) { host_pin_set(ENC_SW, 0); host_advance(40); host_pin_set(ENC_SW, 1); host_advance(40); }
	}
	for (int i = 0; i < 40; i++) { app_poll(); host_advance(100); }
	printf("--- LCD ST7565R (%d frames) ---\n", lcd_frames);
	host_dump(&lcd_ram[0][0], 128, 32);
	printf("--- OLED (%d frames) ---\n", oled_frames);
	host_dump(&oled_ram[0][0], 128, 64);
	return (lcd_frames > 3 && oled_frames > 3) ? 0 : 1;
}
