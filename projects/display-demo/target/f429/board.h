/* display-demo en NUCLEO-F429ZI. Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-F429ZI"

#define CON_PORT	3
#define CON_TX		HAL_PIN('D', 8)
#define CON_RX		HAL_PIN('D', 9)

#define I2C_BUS		0				/* I2C1: SSD1306 en 0x3C */
#define I2C_SCL		HAL_PIN('B', 8)
#define I2C_SDA		HAL_PIN('B', 9)

#define LCD_SPI_BUS	0				/* SPI1 compartido por ST7565R, SSD1306 y ST7735 */
#define SPI1_SCK	HAL_PIN('A', 5)
#define SPI1_MOSI	HAL_PIN('A', 7)
#define LCD_CS		HAL_PIN('D', 14)
#define LCD_A0		HAL_PIN('F', 13)
#define LCD_RST		HAL_PIN('A', 6)
#define OLED_CS		HAL_PIN('D', 15)
#define OLED_DC		HAL_PIN('F', 12)
#define OLED_RST	HAL_PIN('F', 14)
#define TFT_CS		HAL_PIN('E', 0)
#define TFT_DC		HAL_PIN('F', 15)
#define TFT_RST		HAL_PIN('E', 3)
#define TFT_X_OFF	0				/* modulo real 0.96": x 1, y 26 */
#define TFT_Y_OFF	0

#define ST7920_SPI_BUS	3				/* SPI4, igual que GardenISE */
#define ST7920_SCK	HAL_PIN('E', 2)
#define ST7920_MOSI	HAL_PIN('E', 6)
#define ST7920_CS	HAL_PIN('E', 4)
#define ST7920_RST	HAL_PIN('E', 5)

#define ENC_A		HAL_PIN('E', 9)
#define ENC_B		HAL_PIN('E', 11)
#define ENC_SW		HAL_PIN('E', 13)
#define ENC_ACTIVE_HIGH	0

#define HEARTBEAT_LED	{HAL_PIN('B', 0), 1}		/* LD1 */

#endif
