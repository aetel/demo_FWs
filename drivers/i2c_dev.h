#ifndef I2C_DEV_H
#define I2C_DEV_H

#include "hal.h"

/* Un dispositivo I2C = bus + direccion de 7 bits. Lo reciben todos los drivers I2C. */
typedef struct {
	uint8_t bus;
	uint8_t addr;
} i2c_dev_t;

int i2c_dev_read(const i2c_dev_t *d, uint8_t reg, uint8_t *buf, uint16_t len);
int i2c_dev_write(const i2c_dev_t *d, uint8_t reg, const uint8_t *buf, uint16_t len);

/* Callbacks con la firma de ms5607/ltc2959 (handle = const i2c_dev_t *) */
int32_t i2c_dev_cb_read(void *handle, uint8_t reg, void *data, size_t len);
int32_t i2c_dev_cb_write(void *handle, uint8_t reg, const void *data, size_t len);
void i2c_dev_cb_delay_ms(uint32_t ms);

#endif
