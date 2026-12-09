#ifndef HTU31D_H
#define HTU31D_H

#include "i2c_dev.h"

#define HTU31D_ADDR_LOW		0x40
#define HTU31D_ADDR_HIGH	0x41

int htu31d_init(const i2c_dev_t *d);		/* reset + numero de serie con CRC */
int htu31d_read(const i2c_dev_t *d, int32_t *mdeg, int32_t *mrh);	/* milesimas de grado y de %RH */
uint8_t htu31d_crc8(const uint8_t *data, uint8_t len);

#endif
