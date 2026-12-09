#ifndef MS1S1_H
#define MS1S1_H

#include "hal.h"

/* TE MSP100 (MS1S1) por SPI, solo lectura, trama de 32 bits. CS por software. */
typedef struct {
	uint8_t spi_bus;
	hal_pin_t cs;
} ms1s1_t;

int ms1s1_init(ms1s1_t *m, uint8_t spi_bus, hal_pin_t cs);
/* decimas de psi y decimas de grado. 0 si hay dato valido */
int ms1s1_read(ms1s1_t *m, int32_t *psi_x10, int32_t *temp_x10);
int ms1s1_decode(uint32_t frame, int32_t *psi_x10, int32_t *temp_x10);

#endif
