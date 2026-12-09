#ifndef SENSORS_H
#define SENSORS_H

#include <stdint.h>

typedef struct {
	uint8_t lm75b, ina226, htu31d, ms5607, ltc2959, ms1s1, oled, bh1750, adxl;
} sensors_t;

extern sensors_t sens;

/* Recorre el I2C (0x08..0x77), comprueba el SPI y avisa por la consola; inicializa lo que encuentra */
void sensors_scan(void);

/* Todas devuelven 0 si OK. Unidades enteras (sin printf de float) */
int sensors_ina226(int32_t *mv, int32_t *ma_x10);
int sensors_lm75b(int32_t *mdeg);
int sensors_htu31d(int32_t *mdeg, int32_t *mrh);
int sensors_ms5607(int32_t *centi_deg, int32_t *centi_mbar);
int sensors_ltc2959(int32_t *mv, int32_t *ma, int32_t *deci_deg, int32_t *uah);
int sensors_ms1s1(int32_t *psi_x10, int32_t *temp_x10);
int sensors_bh1750(int32_t *lux_x10);
int sensors_adxl(int32_t *x_mg, int32_t *y_mg, int32_t *z_mg);

#endif
