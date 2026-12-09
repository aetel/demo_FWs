#ifndef SPI_BUS_H
#define SPI_BUS_H

#include "hal.h"

/* Perfil de un dispositivo SPI. Varios dispositivos pueden compartir bus con distinta velocidad/modo
 * (p. ej. ST7565R a 10 MHz modo 3 y ST7920 a 500 kHz modo 3): se llama a spi_bus_use() antes de usarlo. */
typedef struct {
	uint8_t bus;
	hal_pin_t sck, miso, mosi;
	uint32_t hz;
	uint8_t mode;
} spi_cfg_t;

/* Reconfigura el bus solo si el perfil activo es otro */
int spi_bus_use(const spi_cfg_t *c);

#endif
