#ifndef SEVENSEG_H
#define SEVENSEG_H

#include "hal.h"

/* N digitos de 7 segmentos (catodo comun) multiplexados: 8 lineas de segmento comunes (a..g, dp) y una
 * linea por digito que activa un transistor NPN (nivel alto = digito encendido).
 * Llamar a sevenseg_tick() cada 1 ms (hal_tick_hook): cada ms se muestra un digito. */
#define SEVENSEG_MAX_DIGITS 4

typedef struct {
	hal_pin_t seg[8];			/* a, b, c, d, e, f, g, dp */
	hal_pin_t digit[SEVENSEG_MAX_DIGITS];	/* base de cada transistor */
	uint8_t n;				/* digitos usados */
	volatile uint8_t pattern[SEVENSEG_MAX_DIGITS];	/* bit0 = a ... bit6 = g, bit7 = dp */
	uint8_t cur;
} sevenseg_t;

void sevenseg_init(sevenseg_t *s);
void sevenseg_tick(sevenseg_t *s);

uint8_t sevenseg_glyph(char c);		/* 0-9, A-F, a-z basicas, '-', ' ' */
void sevenseg_set_text(sevenseg_t *s, const char *txt);	/* un caracter por digito; '.' tras un caracter enciende su dp */
void sevenseg_set_uint(sevenseg_t *s, uint32_t value, uint8_t base);	/* alineado a la derecha, con ceros delante */

#endif
