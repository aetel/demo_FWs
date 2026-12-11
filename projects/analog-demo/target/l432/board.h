/* analog-demo en NUCLEO-L432KC. Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-L432KC"

#define CON_PORT	2
#define CON_TX		HAL_PIN('A', 2)
#define CON_RX		HAL_PIN('A', 15)

#define POT_PIN		HAL_PIN('A', 0)			/* A0, ADC1_IN5 */
#define LDR_PIN		HAL_PIN('A', 1)			/* A1, ADC1_IN6 */

#define SEG_PINS	{HAL_PIN('B', 0), HAL_PIN('B', 1), HAL_PIN('A', 8), HAL_PIN('A', 9), HAL_PIN('A', 10), HAL_PIN('A', 11), HAL_PIN('A', 12), HAL_PIN('B', 4)}
#define DIGIT_PINS	{HAL_PIN('B', 5), HAL_PIN('C', 14)}

#define ENC_A		HAL_PIN('A', 3)
#define ENC_B		HAL_PIN('A', 4)
#define ENC_SW		HAL_PIN('A', 5)
#define ENC_ACTIVE_HIGH	0

#define HEARTBEAT_LED	{HAL_PIN('B', 3), 1}		/* LD3 */
/* Un solo LED RGB no cabe junto al resto: se usan los tres pines que quedan libres */
#define RGB_INIT	{{{HAL_PIN('C', 15), 1}, {HAL_PIN('A', 6), 1}, {HAL_PIN('A', 7), 1}}}

#endif
