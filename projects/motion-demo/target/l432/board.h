/* motion-demo en NUCLEO-L432KC. Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-L432KC"

#define CON_PORT	2
#define CON_TX		HAL_PIN('A', 2)
#define CON_RX		HAL_PIN('A', 15)

#define I2C_BUS		0
#define I2C_SCL		HAL_PIN('B', 6)
#define I2C_SDA		HAL_PIN('B', 7)

#define RGB_INIT	{{{HAL_PIN('B', 0), 1}, {HAL_PIN('B', 1), 1}, {HAL_PIN('A', 0), 1}}}

#endif
