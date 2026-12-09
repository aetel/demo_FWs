#ifndef INPUT_H
#define INPUT_H

#include "hal.h"

/* Eventos de entrada comunes a boton, joystick y encoder */
typedef enum {
	KEY_NONE = 0,
	KEY_UP,
	KEY_DOWN,
	KEY_LEFT,
	KEY_RIGHT,
	KEY_CENTER,
	KEY_ENC_CCW,
	KEY_ENC_CW,
	KEY_ENC_PUSH,
	KEY_BUTTON
} key_t;

/* Cola de eventos (productor: tick de 1 ms en interrupcion; consumidor: bucle principal) */
#define KEYQ_LEN 16U
typedef struct {
	volatile uint8_t head;
	volatile uint8_t tail;
	uint8_t buf[KEYQ_LEN];
} keyq_t;

void keyq_put(keyq_t *q, key_t k);
key_t keyq_get(keyq_t *q);

/* Boton con antirrebote: llamar a button_tick() cada 1 ms. Evento KEY_BUTTON al pulsar */
typedef struct {
	hal_pin_t pin;
	uint8_t active_high;
	uint8_t cnt, state;
} button_t;

void button_init(button_t *b);
void button_tick(button_t *b, keyq_t *q);

/* Joystick de 5 posiciones (pulsadores independientes), tick de 1 ms (muestrea cada 10 ms) */
typedef struct {
	hal_pin_t pin[5];		/* UP, DOWN, LEFT, RIGHT, CENTER */
	uint8_t active_high;
	uint8_t div, cnt[5], state[5];
} joystick_t;

void joystick_init(joystick_t *j);
void joystick_tick(joystick_t *j, keyq_t *q);

/* Encoder en cuadratura con pulsador, tick de 1 ms. Una muesca = 4 pasos */
typedef struct {
	hal_pin_t a, b, sw;
	uint8_t active_high;		/* nivel del pulsador pulsado */
	uint8_t prev, sw_cnt, sw_state;
	int8_t acc;
} encoder_t;

void encoder_init(encoder_t *e);
void encoder_tick(encoder_t *e, keyq_t *q);

#endif
