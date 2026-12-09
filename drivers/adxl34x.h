#ifndef ADXL34X_H
#define ADXL34X_H

#include "hal.h"
#include "i2c_dev.h"

/* ADXL343/345 (DEVID 0xE5) y ADXL344/346. I2C o SPI (modo 3, 4 hilos). */
#define ADXL34X_ADDR_ALT_LOW	0x53	/* ALT ADDRESS (SDO) a masa */
#define ADXL34X_ADDR_ALT_HIGH	0x1D

typedef struct {
	uint8_t spi;			/* 0 = I2C, 1 = SPI */
	i2c_dev_t i2c;
	uint8_t spi_bus;
	hal_pin_t cs;
} adxl34x_t;

void adxl34x_attach_i2c(adxl34x_t *a, uint8_t bus, uint8_t addr7);
void adxl34x_attach_spi(adxl34x_t *a, uint8_t bus, hal_pin_t cs);	/* hal_spi_init(bus, ..., mode 3) ya hecho */

/* ID, +-2 g resolucion completa, 100 Hz, modo medida. 0 si OK */
int adxl34x_init(adxl34x_t *a);
/* Aceleracion en mg (1 g = 1000) */
int adxl34x_read_mg(adxl34x_t *a, int32_t *x, int32_t *y, int32_t *z);
int adxl34x_read_id(adxl34x_t *a, uint8_t *id);

#endif
