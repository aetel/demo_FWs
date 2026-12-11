/* sensors-demo en NUCLEO-L432KC (Nucleo-32): todos los pines del conector estan usados.
 * LCD y MS1S1 comparten SPI1 con distinta velocidad/modo (spi_bus_use). Debe coincidir con la configuracion .emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-L432KC"

#define CON_PORT	2				/* USART2, VCP del ST-LINK */
#define CON_TX		HAL_PIN('A', 2)
#define CON_RX		HAL_PIN('A', 15)

#define I2C_BUS		0				/* I2C1 */
#define I2C_SCL		HAL_PIN('B', 6)
#define I2C_SDA		HAL_PIN('B', 7)

#define LCD_SPI_BUS	0				/* SPI1 */
#define LCD_SCK		HAL_PIN('A', 5)
#define LCD_MOSI	HAL_PIN('A', 7)
#define LCD_CS		HAL_PIN('A', 4)
#define LCD_A0		HAL_PIN('A', 8)
#define LCD_RST		HAL_PIN('A', 11)

#define MS1S1_SPI_BUS	0				/* SPI1 compartido */
#define MS1S1_SCK	HAL_PIN('A', 5)
#define MS1S1_MISO	HAL_PIN('A', 6)
#define MS1S1_CS	HAL_PIN('A', 12)

#define JOY_PINS	{HAL_PIN('A', 1), HAL_PIN('A', 3), HAL_PIN('A', 10), HAL_PIN('B', 4), HAL_PIN('B', 5)}
#define JOY_ACTIVE_HIGH	1

#define ENC_A		HAL_PIN('B', 0)
#define ENC_B		HAL_PIN('B', 1)
#define ENC_SW		HAL_PIN('A', 0)
#define ENC_ACTIVE_HIGH	0

#define LED_COUNT	1
#define LED_INIT	{{HAL_PIN('B', 3), 1}}		/* LD3 verde */
#define RGB_INIT	{{{HAL_PIN('C', 14), 1}, {HAL_PIN('C', 15), 1}, {HAL_PIN('A', 9), 1}}}

#endif
