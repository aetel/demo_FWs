#include "input.h"

#define DEBOUNCE_MS	20U
#define JOY_PERIOD_MS	10U
#define JOY_SAMPLES	3U

void keyq_put(keyq_t *q, key_t k) {
	uint8_t next = (uint8_t)((q->head + 1U) % KEYQ_LEN);

	if (next == q->tail) return;	/* llena: se pierde el evento */
	q->buf[q->head] = (uint8_t)k;
	q->head = next;
}

key_t keyq_get(keyq_t *q) {
	key_t k;

	if (q->head == q->tail) return KEY_NONE;
	k = (key_t)q->buf[q->tail];
	q->tail = (uint8_t)((q->tail + 1U) % KEYQ_LEN);
	return k;
}

static int pressed(hal_pin_t pin, uint8_t active_high) {
	return (hal_gpio_read(pin) != 0) == (active_high != 0);
}

void button_init(button_t *b) {
	hal_gpio_config(b->pin, b->active_high ? HAL_GPIO_IN_PULLDOWN : HAL_GPIO_IN_PULLUP);
	b->cnt = 0;
	b->state = 0;
}

void button_tick(button_t *b, keyq_t *q) {
	uint8_t now = (uint8_t)pressed(b->pin, b->active_high);

	if (now == b->state) {
		b->cnt = 0;
		return;
	}
	if (++b->cnt >= DEBOUNCE_MS) {
		b->state = now;
		b->cnt = 0;
		if (now) keyq_put(q, KEY_BUTTON);
	}
}

void joystick_init(joystick_t *j) {
	uint8_t i;

	for (i = 0; i < 5; i++) {
		hal_gpio_config(j->pin[i], j->active_high ? HAL_GPIO_IN_PULLDOWN : HAL_GPIO_IN_PULLUP);
		j->cnt[i] = 0;
		j->state[i] = 0;
	}
	j->div = 0;
}

void joystick_tick(joystick_t *j, keyq_t *q) {
	static const key_t map[5] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_CENTER};
	uint8_t i, now;

	if (++j->div < JOY_PERIOD_MS) return;
	j->div = 0;
	for (i = 0; i < 5; i++) {
		now = (uint8_t)pressed(j->pin[i], j->active_high);
		if (now == j->state[i]) {
			j->cnt[i] = 0;
		} else if (++j->cnt[i] >= JOY_SAMPLES) {
			j->state[i] = now;
			j->cnt[i] = 0;
			if (now) keyq_put(q, map[i]);
		}
	}
}

/* estado = (A << 1) | B; sentido horario: 00 -> 10 -> 11 -> 01 -> 00 */
static const int8_t step_table[16] = {
	 0, -1,  1,  0,
	 1,  0,  0, -1,
	-1,  0,  0,  1,
	 0,  1, -1,  0
};

static uint8_t enc_state(const encoder_t *e) {
	return (uint8_t)((hal_gpio_read(e->a) ? 2 : 0) | (hal_gpio_read(e->b) ? 1 : 0));
}

void encoder_init(encoder_t *e) {
	hal_gpio_config(e->a, HAL_GPIO_IN_PULLUP);
	hal_gpio_config(e->b, HAL_GPIO_IN_PULLUP);
	hal_gpio_config(e->sw, e->active_high ? HAL_GPIO_IN_PULLDOWN : HAL_GPIO_IN_PULLUP);
	e->prev = enc_state(e);
	e->acc = 0;
	e->sw_cnt = 0;
	e->sw_state = 0;
}

void encoder_tick(encoder_t *e, keyq_t *q) {
	uint8_t cur = enc_state(e), sw;

	if (cur != e->prev) {
		e->acc = (int8_t)(e->acc + step_table[(e->prev << 2) | cur]);
		e->prev = cur;
		if (e->acc >= 4) {
			e->acc = 0;
			keyq_put(q, KEY_ENC_CW);
		} else if (e->acc <= -4) {
			e->acc = 0;
			keyq_put(q, KEY_ENC_CCW);
		}
	}
	sw = (uint8_t)pressed(e->sw, e->active_high);
	if (sw == e->sw_state) {
		e->sw_cnt = 0;
	} else if (++e->sw_cnt >= DEBOUNCE_MS) {
		e->sw_state = sw;
		e->sw_cnt = 0;
		if (sw) keyq_put(q, KEY_ENC_PUSH);
	}
}
