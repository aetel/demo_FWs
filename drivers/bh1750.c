#include "bh1750.h"

#define OP_POWER_ON	0x01
#define OP_RESET	0x07
#define OP_CONT_HRES	0x10

int bh1750_init(const i2c_dev_t *d) {
	uint8_t op = OP_POWER_ON;

	if (hal_i2c_write(d->bus, d->addr, &op, 1) != 0) return -1;
	op = OP_RESET;
	if (hal_i2c_write(d->bus, d->addr, &op, 1) != 0) return -1;
	op = OP_CONT_HRES;
	if (hal_i2c_write(d->bus, d->addr, &op, 1) != 0) return -1;
	hal_delay_ms(180);	/* primera medida: hasta 180 ms */
	return 0;
}

int bh1750_read_lux_x10(const i2c_dev_t *d, int32_t *lux_x10) {
	uint8_t b[2];
	uint32_t raw;

	if (hal_i2c_read(d->bus, d->addr, b, 2) != 0) return -1;
	raw = ((uint32_t)b[0] << 8) | b[1];
	*lux_x10 = (int32_t)(raw * 100U / 12U);
	return 0;
}
