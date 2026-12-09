#ifndef ANALOG_H
#define ANALOG_H

#include "hal.h"

/* Entradas analogicas: potenciometro 0..3.3 V, LDR en divisor, etc. Sobre hal_adc (12 bits) */
#define ANALOG_VREF_MV	3300

int analog_init(hal_pin_t pin);
int analog_read_mv(hal_pin_t pin);		/* mV (0..3300) o <0 */
int analog_read_percent(hal_pin_t pin);		/* 0..100 o <0; media de 8 muestras */

#endif
