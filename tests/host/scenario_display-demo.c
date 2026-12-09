#include "host.h"
#include "app.h"
#include "board.h"
#include <stdio.h>

int main(void) {
	host_cs_lcd = LCD_CS; host_a0_lcd = LCD_A0;
	app_init();
	for (int i = 0; i < 12000; i++) { host_advance(1); app_poll(); }
	printf("LCD ST7565R frames=%d, OLED I2C frames=%d, bytes SPI=%d, reconfiguraciones SPI=%d\n", lcd_frames, oled_frames, spi_bytes, spi_inits);
	printf("--- LCD ST7565R ---\n"); host_dump(&lcd_ram[0][0], 128, 32);
	printf("--- OLED I2C ---\n"); host_dump(&oled_ram[0][0], 128, 64);
	return (lcd_frames > 10 && oled_frames > 10 && spi_bytes > 20000) ? 0 : 1;
}
