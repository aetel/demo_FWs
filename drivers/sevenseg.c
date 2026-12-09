#include "sevenseg.h"

/* bit0 = a ... bit6 = g */
static const uint8_t digits[16] = {
	0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F,	/* 0-9 */
	0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71				/* A b C d E F */
};

uint8_t sevenseg_glyph(char c) {
	if (c >= '0' && c <= '9') return digits[c - '0'];
	if (c >= 'A' && c <= 'F') return digits[10 + (c - 'A')];
	if (c >= 'a' && c <= 'f') return digits[10 + (c - 'a')];
	switch (c) {
	case '-': return 0x40;
	case '_': return 0x08;
	case 'h': case 'H': return 0x76;
	case 'l': case 'L': return 0x38;
	case 'o': return 0x5C;
	case 'n': return 0x54;
	case 'r': return 0x50;
	case 'u': return 0x1C;
	case 'p': case 'P': return 0x73;
	default: return 0x00;
	}
}

void sevenseg_init(sevenseg_t *s) {
	uint8_t i;

	for (i = 0; i < 8; i++) {
		hal_gpio_config(s->seg[i], HAL_GPIO_OUT);
		hal_gpio_write(s->seg[i], 0);
	}
	for (i = 0; i < s->n; i++) {
		hal_gpio_config(s->digit[i], HAL_GPIO_OUT);
		hal_gpio_write(s->digit[i], 0);
		s->pattern[i] = 0;
	}
	s->cur = 0;
}

void sevenseg_tick(sevenseg_t *s) {
	uint8_t i, p;

	for (i = 0; i < s->n; i++) hal_gpio_write(s->digit[i], 0);	/* todo apagado antes de cambiar segmentos: sin fantasmas */
	s->cur = (uint8_t)((s->cur + 1U) % s->n);
	p = s->pattern[s->cur];
	for (i = 0; i < 8; i++) hal_gpio_write(s->seg[i], (p >> i) & 1u);
	hal_gpio_write(s->digit[s->cur], 1);
}

void sevenseg_set_text(sevenseg_t *s, const char *txt) {
	uint8_t i;
	uint8_t pat[SEVENSEG_MAX_DIGITS] = {0, 0, 0, 0};

	for (i = 0; i < s->n && *txt != 0; i++) {
		pat[i] = sevenseg_glyph(*txt++);
		if (*txt == '.') {
			pat[i] |= 0x80;
			txt++;
		}
	}
	for (i = 0; i < s->n; i++) s->pattern[i] = pat[i];
}

void sevenseg_set_uint(sevenseg_t *s, uint32_t value, uint8_t base) {
	uint8_t i;
	uint8_t pat[SEVENSEG_MAX_DIGITS];

	if (base < 2 || base > 16) base = 10;
	for (i = s->n; i > 0; i--) {
		pat[i - 1] = digits[value % base];
		value /= base;
	}
	for (i = 0; i < s->n; i++) s->pattern[i] = pat[i];
}
