#ifndef LED_H
#define LED_H

#include "hal.h"

typedef struct {
	hal_pin_t pin;
	uint8_t active_high;
} led_t;

void led_init(const led_t *l);
void led_set(const led_t *l, int on);
void led_toggle(const led_t *l);

/* LED RGB de 3 pines, bit0 = R, bit1 = G, bit2 = B */
#define RGB_R	(1u << 0)
#define RGB_G	(1u << 1)
#define RGB_B	(1u << 2)

typedef struct {
	led_t c[3];
} rgb_t;

void rgb_init(const rgb_t *r);
void rgb_set(const rgb_t *r, uint8_t mask);

#endif
