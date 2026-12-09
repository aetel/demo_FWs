#ifndef BH1750_H
#define BH1750_H

#include "i2c_dev.h"

#define BH1750_ADDR_LOW		0x23	/* ADDR a masa */
#define BH1750_ADDR_HIGH	0x5C

int bh1750_init(const i2c_dev_t *d);		/* power on + medida continua alta resolucion (1 lx) */
int bh1750_read_lux_x10(const i2c_dev_t *d, int32_t *lux_x10);	/* decimas de lux (cuentas / 1.2) */

#endif
