/* sensors-demo en NUCLEO-F429ZI. Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-F429ZI"

#define CON_PORT	3				/* USART3, VCP del ST-LINK */
#define CON_TX		HAL_PIN('D', 8)
#define CON_RX		HAL_PIN('D', 9)

#define I2C_BUS		0				/* I2C1 */
#define I2C_SCL		HAL_PIN('B', 8)
#define I2C_SDA		HAL_PIN('B', 9)

#define LCD_SPI_BUS	0				/* SPI1 */
#define LCD_SCK		HAL_PIN('A', 5)
#define LCD_MOSI	HAL_PIN('A', 7)
#define LCD_CS		HAL_PIN('D', 14)
#define LCD_A0		HAL_PIN('F', 13)
#define LCD_RST		HAL_PIN('A', 6)

#define MS1S1_SPI_BUS	3				/* SPI4 */
#define MS1S1_SCK	HAL_PIN('E', 2)
#define MS1S1_MISO	HAL_PIN('E', 5)
#define MS1S1_CS	HAL_PIN('E', 4)

#define JOY_PINS	{HAL_PIN('B', 10), HAL_PIN('E', 12), HAL_PIN('E', 14), HAL_PIN('B', 11), HAL_PIN('E', 15)}	/* arriba, abajo, izq, der, centro */
#define JOY_ACTIVE_HIGH	1

#define ENC_A		HAL_PIN('E', 9)
#define ENC_B		HAL_PIN('E', 11)
#define ENC_SW		HAL_PIN('E', 13)
#define ENC_ACTIVE_HIGH	0

#define LED_COUNT	3
#define LED_INIT	{{HAL_PIN('B', 0), 1}, {HAL_PIN('B', 7), 1}, {HAL_PIN('B', 14), 1}}	/* LD1 verde, LD2 azul, LD3 rojo */
#define RGB_INIT	{{{HAL_PIN('D', 13), 1}, {HAL_PIN('D', 12), 1}, {HAL_PIN('D', 11), 1}}}

#endif
