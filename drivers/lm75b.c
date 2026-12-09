#include "lm75b.h"

int lm75b_read_mdeg(const i2c_dev_t *d, int32_t *mdeg) {
	uint8_t raw[2];

	if (i2c_dev_read(d, LM75B_REG_TEMP, raw, 2) != 0) return -1;
	*mdeg = LM75B_TEMP_FROM_REG((uint16_t)((raw[0] << 8) | raw[1]));
	return 0;
}
