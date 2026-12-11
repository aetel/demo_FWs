/* display-demo en NUCLEO-L432KC. Un solo SPI1 compartido por las cuatro pantallas SPI
 * (spi_bus_use cambia velocidad/modo). Debe coincidir con <proyecto>-<target>.emu.json de esta carpeta. */
#ifndef BOARD_H
#define BOARD_H

#include "hal.h"
#include "led.h"

#define BOARD_NAME	"NUCLEO-L432KC"

#define CON_PORT	2
#define CON_TX		HAL_PIN('A', 2)
#define CON_RX		HAL_PIN('A', 15)

#define I2C_BUS		0				/* I2C1: SSD1306 en 0x3C */
#define I2C_SCL		HAL_PIN('B', 6)
#define I2C_SDA		HAL_PIN('B', 7)

#define LCD_SPI_BUS	0				/* SPI1 */
#define SPI1_SCK	HAL_PIN('A', 5)
#define SPI1_MOSI	HAL_PIN('A', 7)
#define LCD_CS		HAL_PIN('A', 4)
#define LCD_A0		HAL_PIN('A', 8)
#define LCD_RST		HAL_PIN('A', 9)
#define OLED_CS		HAL_PIN('A', 10)
#define OLED_DC		HAL_PIN('A', 11)
#define OLED_RST	HAL_PIN('A', 12)
#define TFT_CS		HAL_PIN('B', 0)
#define TFT_DC		HAL_PIN('B', 1)
#define TFT_RST		HAL_PIN('B', 4)
#define TFT_X_OFF	0
#define TFT_Y_OFF	0

#define ST7920_SPI_BUS	0				/* mismo SPI1, a 500 kHz */
#define ST7920_SCK	HAL_PIN('A', 5)
#define ST7920_MOSI	HAL_PIN('A', 7)
#define ST7920_CS	HAL_PIN('B', 5)
#define ST7920_RST	HAL_PIN('C', 14)

#define ENC_A		HAL_PIN('A', 0)
#define ENC_B		HAL_PIN('A', 1)
#define ENC_SW		HAL_PIN('A', 3)
#define ENC_ACTIVE_HIGH	0

#define HEARTBEAT_LED	{HAL_PIN('B', 3), 1}		/* LD3 */

#endif
