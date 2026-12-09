#include "i2c_dev.h"

int i2c_dev_read(const i2c_dev_t *d, uint8_t reg, uint8_t *buf, uint16_t len) {
	return hal_i2c_reg_read(d->bus, d->addr, reg, buf, len);
}

int i2c_dev_write(const i2c_dev_t *d, uint8_t reg, const uint8_t *buf, uint16_t len) {
	return hal_i2c_reg_write(d->bus, d->addr, reg, buf, len);
}

int32_t i2c_dev_cb_read(void *handle, uint8_t reg, void *data, size_t len) {
	return i2c_dev_read((const i2c_dev_t *)handle, reg, (uint8_t *)data, (uint16_t)len);
}

int32_t i2c_dev_cb_write(void *handle, uint8_t reg, const void *data, size_t len) {
	return i2c_dev_write((const i2c_dev_t *)handle, reg, (const uint8_t *)data, (uint16_t)len);
}

void i2c_dev_cb_delay_ms(uint32_t ms) {
	hal_delay_ms(ms);
}
