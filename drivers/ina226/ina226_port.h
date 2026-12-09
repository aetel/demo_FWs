#ifndef INA226_PORT_H
#define INA226_PORT_H

#include "driver_ina226.h"
#include "../i2c_dev.h"

typedef struct {
	ina226_handle_t h;
	i2c_dev_t dev;
} ina226_port_t;

/* Enlaza libdriver con hal_i2c, resetea y calibra para shunt_ohm. 0 si OK */
int ina226_port_init(ina226_port_t *p, uint8_t bus, double shunt_ohm);
int ina226_port_read(ina226_port_t *p, float *bus_mv, float *current_ma);

#endif
