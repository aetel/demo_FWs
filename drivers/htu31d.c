#include "htu31d.h"

#define CMD_RESET	0x1E
#define CMD_SERIAL	0x0A
#define CMD_READ_T_RH	0x00
#define CMD_CONVERT	0x40
#define OSR_MAX		3

uint8_t htu31d_crc8(const uint8_t *data, uint8_t len) {
	uint8_t crc = 0, i, bit;

	for (i = 0; i < len; i++) {
		crc ^= data[i];
		for (bit = 0; bit < 8; bit++) {
			crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
		}
	}
	return crc;
}

int htu31d_init(const i2c_dev_t *d) {
	uint8_t s[4];

	if (i2c_dev_write(d, CMD_RESET, NULL, 0) != 0) return -1;
	hal_delay_ms(20);
	if (i2c_dev_read(d, CMD_SERIAL, s, 4) != 0) return -1;
	return (htu31d_crc8(s, 3) == s[3]) ? 0 : -1;
}

int htu31d_read(const i2c_dev_t *d, int32_t *mdeg, int32_t *mrh) {
	uint8_t b[6];
	uint32_t t, h;

	if (i2c_dev_write(d, (uint8_t)(CMD_CONVERT | (OSR_MAX << 3) | (OSR_MAX << 1)), NULL, 0) != 0) return -1;
	hal_delay_ms(25);
	if (i2c_dev_read(d, CMD_READ_T_RH, b, 6) != 0) return -1;
	if (htu31d_crc8(b, 2) != b[2] || htu31d_crc8(b + 3, 2) != b[5]) return -1;
	t = ((uint32_t)b[0] << 8) | b[1];
	h = ((uint32_t)b[3] << 8) | b[4];
	*mdeg = (int32_t)(-40000 + (int64_t)165000 * t / 65535);
	*mrh = (int32_t)((int64_t)100000 * h / 65535);
	return 0;
}
