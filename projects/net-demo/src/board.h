#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

#define LED_LD1 (1u << 0)	/* verde, PB0  */
#define LED_LD2 (1u << 1)	/* azul,  PB7  */
#define LED_LD3 (1u << 2)	/* rojo,  PB14 */

#define RGB_R (1u << 0)		/* PD13 */
#define RGB_G (1u << 1)		/* PD12 */
#define RGB_B (1u << 2)		/* PD11 */

void board_init(void);
void board_led_set(uint8_t mask);
uint8_t board_led_get(void);
void board_led_toggle(uint8_t mask);
int board_button_pressed(void);
void board_rgb_set(uint8_t mask);

#endif
