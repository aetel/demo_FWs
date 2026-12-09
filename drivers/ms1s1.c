#include "ms1s1.h"

#define OUTPUT_MIN	1000
#define OUTPUT_MAX	15000
#define PSI_MAX		100

int ms1s1_decode(uint32_t frame, int32_t *psi_x10, int32_t *temp_x10) {
	int32_t status = (int32_t)(frame >> 30);
	int32_t p = (int32_t)((frame >> 16) & 0x3FFF);
	int32_t t = (int32_t)((frame >> 5) & 0x7FF);

	if (frame == 0 || frame == 0xFFFFFFFFu || status != 0) return -1;
	*psi_x10 = (p - OUTPUT_MIN) * PSI_MAX * 10 / (OUTPUT_MAX - OUTPUT_MIN);
	*temp_x10 = t * 2000 / 2047 - 500;
	return 0;
}

int ms1s1_init(ms1s1_t *m, uint8_t spi_bus, hal_pin_t cs) {
	m->spi_bus = spi_bus;
	m->cs = cs;
	hal_gpio_config(cs, HAL_GPIO_OUT);
	hal_gpio_write(cs, 1);
	return 0;
}

int ms1s1_read(ms1s1_t *m, int32_t *psi_x10, int32_t *temp_x10) {
	uint8_t b[4] = {0, 0, 0, 0};
	int r;

	hal_gpio_write(m->cs, 0);
	r = hal_spi_transfer(m->spi_bus, NULL, b, 4);
	hal_gpio_write(m->cs, 1);
	if (r != 0) return -1;
	return ms1s1_decode(((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3], psi_x10, temp_x10);
}
