#include "log.h"
#include "config.h"
#include "stm32f4xx_hal.h"
#include <stdarg.h>
#include <stdio.h>

static UART_HandleTypeDef huart;

void log_init(void) {
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_GPIOD_CLK_ENABLE();
	__HAL_RCC_USART3_CLK_ENABLE();
	gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_PULLUP;
	gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF7_USART3;
	HAL_GPIO_Init(GPIOD, &gpio);

	huart.Instance = USART3;
	huart.Init.BaudRate = LOG_BAUD;
	huart.Init.WordLength = UART_WORDLENGTH_8B;
	huart.Init.StopBits = UART_STOPBITS_1;
	huart.Init.Parity = UART_PARITY_NONE;
	huart.Init.Mode = UART_MODE_TX;
	huart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
	huart.Init.OverSampling = UART_OVERSAMPLING_16;
	HAL_UART_Init(&huart);
}

void log_printf(const char *fmt, ...) {
	char line[160];
	va_list ap;
	int n;

	n = snprintf(line, sizeof line, "[%7lu] ", (unsigned long)HAL_GetTick());
	va_start(ap, fmt);
	n += vsnprintf(line + n, sizeof line - 3 - (size_t)n, fmt, ap);
	va_end(ap);
	if (n > (int)sizeof line - 3) {
		n = (int)sizeof line - 3;
	}
	line[n++] = '\r';
	line[n++] = '\n';
	HAL_UART_Transmit(&huart, (uint8_t *)line, (uint16_t)n, 50);
}
