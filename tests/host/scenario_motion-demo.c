#include "host.h"
#include "app.h"
#include "board.h"
#include <stdio.h>

static const rgb_t rgb = RGB_INIT;
static int rgbv(void) { return host_pin(rgb.c[0].pin) | (host_pin(rgb.c[1].pin) << 1) | (host_pin(rgb.c[2].pin) << 2); }

int main(void) {
	int bad = 0;
	app_init();
	for (int i = 0; i < 500; i++) { host_advance(1); app_poll(); }
	printf("plano: RGB=%d (esperado 2 = verde)\n", rgbv());
	if (rgbv() != 2) bad++;
	adxl_x = 128; adxl_y = 0;			/* +0.5 g en X */
	for (int i = 0; i < 500; i++) { host_advance(1); app_poll(); }
	printf("x +0.5 g: RGB=%d (esperado 1 = rojo)\n", rgbv());
	if (rgbv() != 1) bad++;
	host_dump(&oled_ram[0][0], 128, 64);
	return (bad || oled_frames < 10) ? 1 : 0;
}
