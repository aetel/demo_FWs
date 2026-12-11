/* analog-demo en NUCLEO-F429ZI. Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-F429ZI"

#define CON_PORT	3
#define CON_TX		HAL_PIN('D', 8)
#define CON_RX		HAL_PIN('D', 9)

#define POT_PIN		HAL_PIN('A', 3)			/* A0 del Zio, ADC1_IN3 */
#define LDR_PIN		HAL_PIN('C', 0)			/* A1 del Zio, ADC1_IN10 */

/* 7 segmentos: a b c d e f g dp (catodo comun) y base de cada transistor (digito 1 = decenas, 2 = unidades) */
#define SEG_PINS	{HAL_PIN('G', 0), HAL_PIN('G', 1), HAL_PIN('G', 2), HAL_PIN('G', 3), HAL_PIN('G', 4), HAL_PIN('G', 5), HAL_PIN('G', 6), HAL_PIN('G', 7)}
#define DIGIT_PINS	{HAL_PIN('G', 8), HAL_PIN('G', 9)}

#define ENC_A		HAL_PIN('E', 9)
#define ENC_B		HAL_PIN('E', 11)
#define ENC_SW		HAL_PIN('E', 13)
#define ENC_ACTIVE_HIGH	0

#define HEARTBEAT_LED	{HAL_PIN('B', 0), 1}		/* LD1 */
#define RGB_INIT	{{{HAL_PIN('D', 13), 1}, {HAL_PIN('D', 12), 1}, {HAL_PIN('D', 11), 1}}}

#endif
