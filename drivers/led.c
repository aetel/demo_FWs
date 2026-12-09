#include "led.h"

void led_init(const led_t *l) {
	hal_gpio_config(l->pin, HAL_GPIO_OUT);
	led_set(l, 0);
}

void led_set(const led_t *l, int on) {
	hal_gpio_write(l->pin, (on != 0) == (l->active_high != 0));
}

void led_toggle(const led_t *l) {
	int level = hal_gpio_read(l->pin);

	hal_gpio_write(l->pin, !level);
}

void rgb_init(const rgb_t *r) {
	uint8_t i;

	for (i = 0; i < 3; i++) led_init(&r->c[i]);
}

void rgb_set(const rgb_t *r, uint8_t mask) {
	uint8_t i;

	for (i = 0; i < 3; i++) led_set(&r->c[i], (mask >> i) & 1u);
}
