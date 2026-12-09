#include "analog.h"

#define SAMPLES 8

int analog_init(hal_pin_t pin) {
	return hal_adc_init(pin);
}

static int avg(hal_pin_t pin) {
	int i, v, sum = 0;

	for (i = 0; i < SAMPLES; i++) {
		v = hal_adc_read(pin);
		if (v < 0) return -1;
		sum += v;
	}
	return sum / SAMPLES;
}

int analog_read_mv(hal_pin_t pin) {
	int v = avg(pin);

	return (v < 0) ? -1 : (int)((int32_t)v * ANALOG_VREF_MV / 4095);
}

int analog_read_percent(hal_pin_t pin) {
	int v = avg(pin);

	return (v < 0) ? -1 : (int)((int32_t)v * 100 / 4095);
}
