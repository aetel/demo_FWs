#include "board.h"
#include "stm32f4xx_hal.h"

#define LEDS_PORT	GPIOB
#define LEDS_PINS	(GPIO_PIN_0 | GPIO_PIN_7 | GPIO_PIN_14)
#define RGB_PORT	GPIOD
#define RGB_PINS	(GPIO_PIN_13 | GPIO_PIN_12 | GPIO_PIN_11)

static uint8_t led_state;
static const uint16_t led_pin[3] = {GPIO_PIN_0, GPIO_PIN_7, GPIO_PIN_14};
static const uint16_t rgb_pin[3] = {GPIO_PIN_13, GPIO_PIN_12, GPIO_PIN_11};

static void port_write(GPIO_TypeDef *port, const uint16_t *pins, uint8_t mask) {
	uint32_t set = 0, clr = 0;
	uint32_t i;

	for (i = 0; i < 3; i++) {
		if (mask & (1u << i)) {
			set |= pins[i];
		} else {
			clr |= pins[i];
		}
	}
	port->BSRR = set | (clr << 16);
}

void board_init(void) {
	GPIO_InitTypeDef gpio;

	__HAL_RCC_GPIOB_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();
	__HAL_RCC_GPIOD_CLK_ENABLE();

	gpio.Mode = GPIO_MODE_OUTPUT_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	gpio.Alternate = 0;

	gpio.Pin = LEDS_PINS;
	HAL_GPIO_Init(LEDS_PORT, &gpio);
	gpio.Pin = RGB_PINS;
	HAL_GPIO_Init(RGB_PORT, &gpio);

	gpio.Pin = GPIO_PIN_13;
	gpio.Mode = GPIO_MODE_INPUT;
	gpio.Pull = GPIO_PULLDOWN;
	HAL_GPIO_Init(GPIOC, &gpio);

	board_led_set(0);
	board_rgb_set(0);
}

void board_led_set(uint8_t mask) {
	led_state = mask & 7u;
	port_write(LEDS_PORT, led_pin, led_state);
}

uint8_t board_led_get(void) {
	return led_state;
}

void board_led_toggle(uint8_t mask) {
	board_led_set(led_state ^ mask);
}

/* B1 (PC13, active high) with a 30 ms debounce; true once per press */
int board_button_pressed(void) {
	static uint32_t since;
	static uint8_t last;
	uint8_t now = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_SET;
	uint32_t t = HAL_GetTick();

	if (now == last || t - since < 30) {
		return 0;
	}
	since = t;
	last = now;
	return now;
}

void board_rgb_set(uint8_t mask) {
	port_write(RGB_PORT, rgb_pin, mask);
}
