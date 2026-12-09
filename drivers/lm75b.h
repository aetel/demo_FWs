#ifndef LM75B_H
#define LM75B_H

#include "i2c_dev.h"

#define LM75B_ADDR		0x48
#define LM75B_REG_TEMP		0x00

/* 11 bits en [15:5], 0.125 C/bit, complemento a 2. Division (no desplazamiento) para conservar el signo. */
#define LM75B_TEMP_FROM_REG(reg)	((int32_t)((int16_t)(reg) / 32) * 125)

/* Temperatura en milesimas de grado */
int lm75b_read_mdeg(const i2c_dev_t *d, int32_t *mdeg);

#endif
