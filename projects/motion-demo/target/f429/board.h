/* motion-demo en NUCLEO-F429ZI. Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-F429ZI"

#define CON_PORT	3
#define CON_TX		HAL_PIN('D', 8)
#define CON_RX		HAL_PIN('D', 9)

#define I2C_BUS		0
#define I2C_SCL		HAL_PIN('B', 8)
#define I2C_SDA		HAL_PIN('B', 9)

#define RGB_INIT	{{{HAL_PIN('D', 13), 1}, {HAL_PIN('D', 12), 1}, {HAL_PIN('D', 11), 1}}}

#endif
