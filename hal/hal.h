/* HAL de AETEL: unica API de hardware que ven los drivers y las apps.
 * Cada chip la implementa en platform/<chip>/hal_port.c. Sin RTOS: bucle principal + tick de 1 ms.
 * Todas las funciones devuelven 0 si OK y <0 si error (salvo que se indique). */
#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- tiempo ---- */
void hal_init(void);				/* reloj, SysTick 1 kHz; llamar primero en main() */
uint32_t hal_millis(void);
void hal_delay_ms(uint32_t ms);			/* no usar desde interrupciones */
void hal_delay_us(uint32_t us);			/* espera activa, nunca menos de lo pedido */
void hal_tick_hook(void (*cb)(void));		/* cb se llama cada 1 ms desde la ISR de SysTick (NULL la quita) */

/* ---- GPIO ---- */
typedef uint8_t hal_pin_t;
#define HAL_PIN(port, n)	((hal_pin_t)((((port) - 'A') << 4) | (n)))	/* HAL_PIN('A', 5) = PA5 */
#define HAL_PIN_NONE		((hal_pin_t)0xFF)

typedef enum {
	HAL_GPIO_IN,
	HAL_GPIO_IN_PULLUP,
	HAL_GPIO_IN_PULLDOWN,
	HAL_GPIO_OUT,
	HAL_GPIO_OUT_OD
} hal_gpio_mode_t;

void hal_gpio_config(hal_pin_t pin, hal_gpio_mode_t mode);
void hal_gpio_write(hal_pin_t pin, int level);
int hal_gpio_read(hal_pin_t pin);

/* ---- I2C maestro (direcciones de 7 bits). bus 0 = I2C1, 1 = I2C2, ... ---- */
int hal_i2c_init(uint8_t bus, hal_pin_t scl, hal_pin_t sda, uint32_t hz);
int hal_i2c_write(uint8_t bus, uint8_t addr7, const uint8_t *data, uint16_t len);
int hal_i2c_read(uint8_t bus, uint8_t addr7, uint8_t *data, uint16_t len);
int hal_i2c_reg_read(uint8_t bus, uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len);	/* W reg, START repetido, R */
int hal_i2c_reg_write(uint8_t bus, uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len);	/* len 0 = solo el byte reg */
int hal_i2c_probe(uint8_t bus, uint8_t addr7);		/* 0 si alguien contesta (escribe un 0x00) */

/* ---- SPI maestro, 8 bits, MSB primero. bus 0 = SPI1, 1 = SPI2, ... CS lo maneja el driver con hal_gpio.
 * mode = (CPOL << 1) | CPHA. Se puede llamar de nuevo para cambiar velocidad/modo del bus. ---- */
int hal_spi_init(uint8_t bus, hal_pin_t sck, hal_pin_t miso, hal_pin_t mosi, uint32_t hz, uint8_t mode);
int hal_spi_transfer(uint8_t bus, const uint8_t *tx, uint8_t *rx, uint16_t len);	/* tx NULL: envia 0xFF; rx NULL: descarta */

/* ---- ADC de 12 bits (0..4095) ---- */
int hal_adc_init(hal_pin_t pin);
int hal_adc_read(hal_pin_t pin);		/* cuentas 0..4095, <0 si error */

/* ---- UART 8N1. port = numero del USART/UART (3 = USART3) ---- */
int hal_uart_init(uint8_t port, hal_pin_t tx, hal_pin_t rx, uint32_t baud);
int hal_uart_write(uint8_t port, const uint8_t *data, uint16_t len);
int hal_uart_read(uint8_t port, uint8_t *byte);	/* 1 si hay un byte, 0 si no, <0 error */

#ifdef __cplusplus
}
#endif

#endif
