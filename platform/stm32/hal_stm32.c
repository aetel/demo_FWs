/* Implementacion de hal/hal.h sobre STM32Cube HAL, comun a F4 y L4 (las diferencias van en #if). */
#include "hal.h"

#if defined(STM32F429xx)
#include "stm32f4xx_hal.h"
#define FAMILY_F4 1
#elif defined(STM32L432xx)
#include "stm32l4xx_hal.h"
#define FAMILY_L4 1
#else
#error "Chip no soportado: define STM32F429xx o STM32L432xx"
#endif

#define IO_TIMEOUT_MS 100U

extern void hal_clock_config(void);	/* platform/<chip>/clock.c */

/* ------------------------------------------------------------------ tiempo */

static void (*tick_cb)(void);

void SysTick_Handler(void) {
	HAL_IncTick();
	if (tick_cb != NULL) tick_cb();
}

void hal_init(void) {
	HAL_Init();
	hal_clock_config();
	SystemCoreClockUpdate();
}

uint32_t hal_millis(void) { return HAL_GetTick(); }
void hal_delay_ms(uint32_t ms) { HAL_Delay(ms); }
void hal_tick_hook(void (*cb)(void)) { tick_cb = cb; }

void hal_delay_us(uint32_t us) {
	volatile uint32_t i;
	uint32_t n = us * (SystemCoreClock / 1000000U) / 2U;

	if (n == 0) n = 1;
	for (i = 0; i < n; i++) {
		__NOP();
	}
}

/* ------------------------------------------------------------------ GPIO */

static GPIO_TypeDef *port_of(hal_pin_t p) {
	return (GPIO_TypeDef *)(GPIOA_BASE + (uint32_t)(p >> 4) * 0x400U);
}

static uint16_t mask_of(hal_pin_t p) {
	return (uint16_t)(1u << (p & 15u));
}

static void port_clock(hal_pin_t p) {
	volatile uint32_t t;

#if FAMILY_F4
	RCC->AHB1ENR |= (1u << (p >> 4));
	t = RCC->AHB1ENR;
#else
	RCC->AHB2ENR |= (1u << (p >> 4));
	t = RCC->AHB2ENR;
#endif
	(void)t;
}

static void pin_init(hal_pin_t p, uint32_t mode, uint32_t pull, uint32_t speed, uint32_t af) {
	GPIO_InitTypeDef g;

	port_clock(p);
	g.Pin = mask_of(p);
	g.Mode = mode;
	g.Pull = pull;
	g.Speed = speed;
	g.Alternate = af;
	HAL_GPIO_Init(port_of(p), &g);
}

void hal_gpio_config(hal_pin_t pin, hal_gpio_mode_t mode) {
	switch (mode) {
	case HAL_GPIO_IN:		pin_init(pin, GPIO_MODE_INPUT, GPIO_NOPULL, GPIO_SPEED_FREQ_LOW, 0); break;
	case HAL_GPIO_IN_PULLUP:	pin_init(pin, GPIO_MODE_INPUT, GPIO_PULLUP, GPIO_SPEED_FREQ_LOW, 0); break;
	case HAL_GPIO_IN_PULLDOWN:	pin_init(pin, GPIO_MODE_INPUT, GPIO_PULLDOWN, GPIO_SPEED_FREQ_LOW, 0); break;
	case HAL_GPIO_OUT:		pin_init(pin, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, GPIO_SPEED_FREQ_HIGH, 0); break;
	case HAL_GPIO_OUT_OD:		pin_init(pin, GPIO_MODE_OUTPUT_OD, GPIO_NOPULL, GPIO_SPEED_FREQ_HIGH, 0); break;
	default: break;
	}
}

void hal_gpio_write(hal_pin_t pin, int level) {
	port_of(pin)->BSRR = level ? (uint32_t)mask_of(pin) : ((uint32_t)mask_of(pin) << 16);
}

int hal_gpio_read(hal_pin_t pin) {
	return (port_of(pin)->IDR & mask_of(pin)) ? 1 : 0;
}

/* ------------------------------------------------------------------ I2C */

#define I2C_BUSES 3
static I2C_HandleTypeDef hi2c[I2C_BUSES];
static uint8_t i2c_up[I2C_BUSES];

static I2C_TypeDef *i2c_inst(uint8_t bus) {
	switch (bus) {
	case 0: return I2C1;
#ifdef I2C2
	case 1: return I2C2;
#endif
#ifdef I2C3
	case 2: return I2C3;
#endif
	default: return NULL;
	}
}

static void i2c_clock(uint8_t bus) {
	switch (bus) {
	case 0: __HAL_RCC_I2C1_CLK_ENABLE(); break;
#ifdef I2C2
	case 1: __HAL_RCC_I2C2_CLK_ENABLE(); break;
#endif
#ifdef I2C3
	case 2: __HAL_RCC_I2C3_CLK_ENABLE(); break;
#endif
	default: break;
	}
}

static int i2c_setup(uint8_t bus, uint32_t hz) {
	I2C_HandleTypeDef *h = &hi2c[bus];

	h->Instance = i2c_inst(bus);
#if FAMILY_F4
	h->Init.ClockSpeed = hz;
	h->Init.DutyCycle = I2C_DUTYCYCLE_2;
#else
	/* I2CCLK = PCLK1 = 80 MHz (ver platform/l432/clock.c) */
	h->Init.Timing = (hz > 100000U) ? 0x00702991U : 0x10909CECU;
	h->Init.OwnAddress2Masks = I2C_OA2_NOMASK;
#endif
	h->Init.OwnAddress1 = 0;
	h->Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
	h->Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
	h->Init.OwnAddress2 = 0;
	h->Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
	h->Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
	if (HAL_I2C_Init(h) != HAL_OK) return -1;
#if FAMILY_L4
	HAL_I2CEx_ConfigAnalogFilter(h, I2C_ANALOGFILTER_ENABLE);
	HAL_I2CEx_ConfigDigitalFilter(h, 0);
#endif
	return 0;
}

static uint32_t i2c_hz[I2C_BUSES];

int hal_i2c_init(uint8_t bus, hal_pin_t scl, hal_pin_t sda, uint32_t hz) {
	if (bus >= I2C_BUSES || i2c_inst(bus) == NULL) return -1;
	i2c_clock(bus);
	pin_init(scl, GPIO_MODE_AF_OD, GPIO_PULLUP, GPIO_SPEED_FREQ_HIGH, GPIO_AF4_I2C1);	/* AF4 en I2C1..3 de F4 y L4 */
	pin_init(sda, GPIO_MODE_AF_OD, GPIO_PULLUP, GPIO_SPEED_FREQ_HIGH, GPIO_AF4_I2C1);
	i2c_hz[bus] = hz;
	if (i2c_setup(bus, hz) != 0) return -1;
	i2c_up[bus] = 1;
	return 0;
}

/* Tras un error el periferico puede quedar bloqueado: se reinicia */
static int i2c_result(uint8_t bus, HAL_StatusTypeDef st) {
	if (st == HAL_OK) return 0;
	if (HAL_I2C_GetState(&hi2c[bus]) != HAL_I2C_STATE_READY) {
		HAL_I2C_DeInit(&hi2c[bus]);
		i2c_setup(bus, i2c_hz[bus]);
	}
	return -1;
}

#define I2C_OK(bus) ((bus) < I2C_BUSES && i2c_up[bus])

int hal_i2c_write(uint8_t bus, uint8_t addr7, const uint8_t *data, uint16_t len) {
	if (!I2C_OK(bus)) return -1;
	return i2c_result(bus, HAL_I2C_Master_Transmit(&hi2c[bus], (uint16_t)(addr7 << 1), (uint8_t *)data, len, IO_TIMEOUT_MS));
}

int hal_i2c_read(uint8_t bus, uint8_t addr7, uint8_t *data, uint16_t len) {
	if (!I2C_OK(bus)) return -1;
	return i2c_result(bus, HAL_I2C_Master_Receive(&hi2c[bus], (uint16_t)(addr7 << 1), data, len, IO_TIMEOUT_MS));
}

int hal_i2c_reg_read(uint8_t bus, uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len) {
	if (!I2C_OK(bus)) return -1;
	return i2c_result(bus, HAL_I2C_Mem_Read(&hi2c[bus], (uint16_t)(addr7 << 1), reg, I2C_MEMADD_SIZE_8BIT, data, len, IO_TIMEOUT_MS));
}

int hal_i2c_reg_write(uint8_t bus, uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len) {
	if (!I2C_OK(bus)) return -1;
	if (len == 0) return hal_i2c_write(bus, addr7, &reg, 1);
	return i2c_result(bus, HAL_I2C_Mem_Write(&hi2c[bus], (uint16_t)(addr7 << 1), reg, I2C_MEMADD_SIZE_8BIT, (uint8_t *)data, len, IO_TIMEOUT_MS));
}

int hal_i2c_probe(uint8_t bus, uint8_t addr7) {
	static const uint8_t zero = 0;

	return hal_i2c_write(bus, addr7, &zero, 1);
}

/* ------------------------------------------------------------------ SPI */

#define SPI_BUSES 6
static SPI_HandleTypeDef hspi[SPI_BUSES];
static uint8_t spi_up[SPI_BUSES];

static SPI_TypeDef *spi_inst(uint8_t bus) {
	switch (bus) {
	case 0: return SPI1;
#ifdef SPI2
	case 1: return SPI2;
#endif
#ifdef SPI3
	case 2: return SPI3;
#endif
#ifdef SPI4
	case 3: return SPI4;
#endif
#ifdef SPI5
	case 4: return SPI5;
#endif
#ifdef SPI6
	case 5: return SPI6;
#endif
	default: return NULL;
	}
}

static void spi_clock(uint8_t bus) {
	switch (bus) {
	case 0: __HAL_RCC_SPI1_CLK_ENABLE(); break;
#ifdef SPI2
	case 1: __HAL_RCC_SPI2_CLK_ENABLE(); break;
#endif
#ifdef SPI3
	case 2: __HAL_RCC_SPI3_CLK_ENABLE(); break;
#endif
#ifdef SPI4
	case 3: __HAL_RCC_SPI4_CLK_ENABLE(); break;
#endif
#ifdef SPI5
	case 4: __HAL_RCC_SPI5_CLK_ENABLE(); break;
#endif
#ifdef SPI6
	case 5: __HAL_RCC_SPI6_CLK_ENABLE(); break;
#endif
	default: break;
	}
}

/* SPI1, SPI4, SPI5 y SPI6 cuelgan de APB2; SPI2 y SPI3 de APB1 */
static uint32_t spi_pclk(uint8_t bus) {
	return (bus == 1 || bus == 2) ? HAL_RCC_GetPCLK1Freq() : HAL_RCC_GetPCLK2Freq();
}

static uint32_t spi_af(uint8_t bus) {
	return (bus == 2) ? 6U : 5U;	/* SPI3 = AF6, el resto AF5 en F4 y L4 */
}

int hal_spi_init(uint8_t bus, hal_pin_t sck, hal_pin_t miso, hal_pin_t mosi, uint32_t hz, uint8_t mode) {
	SPI_HandleTypeDef *h;
	uint32_t pclk, n = 0;

	if (bus >= SPI_BUSES || spi_inst(bus) == NULL) return -1;
	h = &hspi[bus];
	spi_clock(bus);
	pin_init(sck, GPIO_MODE_AF_PP, (mode & 2u) ? GPIO_PULLUP : GPIO_PULLDOWN, GPIO_SPEED_FREQ_VERY_HIGH, spi_af(bus));
	if (mosi != HAL_PIN_NONE) pin_init(mosi, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_SPEED_FREQ_VERY_HIGH, spi_af(bus));
	if (miso != HAL_PIN_NONE) pin_init(miso, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_SPEED_FREQ_VERY_HIGH, spi_af(bus));

	pclk = spi_pclk(bus);
	while (n < 7 && pclk / (2U << n) > hz) n++;	/* divisor 2 << n: el mayor que no pasa de hz */

	h->Instance = spi_inst(bus);
	h->Init.Mode = SPI_MODE_MASTER;
	h->Init.Direction = SPI_DIRECTION_2LINES;
	h->Init.DataSize = SPI_DATASIZE_8BIT;
	h->Init.CLKPolarity = (mode & 2u) ? SPI_POLARITY_HIGH : SPI_POLARITY_LOW;
	h->Init.CLKPhase = (mode & 1u) ? SPI_PHASE_2EDGE : SPI_PHASE_1EDGE;
	h->Init.NSS = SPI_NSS_SOFT;
	h->Init.BaudRatePrescaler = n << 3;		/* SPI_BAUDRATEPRESCALER_2 .. _256 = 0, 8, ..., 56 */
	h->Init.FirstBit = SPI_FIRSTBIT_MSB;
	h->Init.TIMode = SPI_TIMODE_DISABLE;
	h->Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
	h->Init.CRCPolynomial = 7;
#ifdef SPI_NSS_PULSE_DISABLE
	h->Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
#endif
	if (HAL_SPI_Init(h) != HAL_OK) return -1;
	spi_up[bus] = 1;
	return 0;
}

int hal_spi_transfer(uint8_t bus, const uint8_t *tx, uint8_t *rx, uint16_t len) {
	static const uint8_t ff[32] = {
		0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
		0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
	};
	SPI_HandleTypeDef *h;
	uint16_t k;
	HAL_StatusTypeDef st = HAL_OK;

	if (bus >= SPI_BUSES || !spi_up[bus] || len == 0) return -1;
	h = &hspi[bus];
	if (tx != NULL && rx != NULL) {
		st = HAL_SPI_TransmitReceive(h, (uint8_t *)tx, rx, len, IO_TIMEOUT_MS);
	} else if (tx != NULL) {
		st = HAL_SPI_Transmit(h, (uint8_t *)tx, len, IO_TIMEOUT_MS);
	} else {
		while (len > 0 && st == HAL_OK) {
			k = (len > sizeof(ff)) ? (uint16_t)sizeof(ff) : len;
			if (rx != NULL) {
				st = HAL_SPI_TransmitReceive(h, (uint8_t *)ff, rx, k, IO_TIMEOUT_MS);
				rx += k;
			} else {
				st = HAL_SPI_Transmit(h, (uint8_t *)ff, k, IO_TIMEOUT_MS);
			}
			len = (uint16_t)(len - k);
		}
	}
	return (st == HAL_OK) ? 0 : -1;
}

/* ------------------------------------------------------------------ ADC */

static ADC_HandleTypeDef hadc;
static uint8_t adc_up;

/* Pin -> numero de canal de ADC1 (-1 si el pin no tiene) */
static int adc_chan_num(hal_pin_t p) {
	uint8_t port = (uint8_t)(p >> 4), n = (uint8_t)(p & 15u);

#if FAMILY_F4
	if (port == 0 && n <= 7) return n;			/* PA0..PA7  = IN0..IN7 */
	if (port == 1 && n <= 1) return 8 + n;			/* PB0, PB1  = IN8, IN9 */
	if (port == 2 && n <= 5) return 10 + n;			/* PC0..PC5  = IN10..IN15 */
#else
	if (port == 0 && n <= 7) return 5 + n;	/* PA0..PA7  = IN5..IN12 */
	if (port == 1 && n == 0) return 15;			/* PB0 = IN15 */
	if (port == 1 && n == 1) return 16;			/* PB1 = IN16 */
#endif
	return -1;
}

static uint32_t adc_chan_macro(int n) {
	switch (n) {
	case 0: return ADC_CHANNEL_0;
	case 1: return ADC_CHANNEL_1;
	case 2: return ADC_CHANNEL_2;
	case 3: return ADC_CHANNEL_3;
	case 4: return ADC_CHANNEL_4;
	case 5: return ADC_CHANNEL_5;
	case 6: return ADC_CHANNEL_6;
	case 7: return ADC_CHANNEL_7;
	case 8: return ADC_CHANNEL_8;
	case 9: return ADC_CHANNEL_9;
	case 10: return ADC_CHANNEL_10;
	case 11: return ADC_CHANNEL_11;
	case 12: return ADC_CHANNEL_12;
	case 13: return ADC_CHANNEL_13;
	case 14: return ADC_CHANNEL_14;
	case 15: return ADC_CHANNEL_15;
	default: return ADC_CHANNEL_16;
	}
}

int hal_adc_init(hal_pin_t pin) {
	if (adc_chan_num(pin) < 0) return -1;
	pin_init(pin, GPIO_MODE_ANALOG, GPIO_NOPULL, GPIO_SPEED_FREQ_LOW, 0);
	if (adc_up) return 0;
	hadc.Instance = ADC1;
#if FAMILY_F4
	__HAL_RCC_ADC1_CLK_ENABLE();
	hadc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
	hadc.Init.ScanConvMode = DISABLE;
	hadc.Init.ContinuousConvMode = DISABLE;
	hadc.Init.DiscontinuousConvMode = DISABLE;
	hadc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
	hadc.Init.DMAContinuousRequests = DISABLE;
#else
	__HAL_RCC_ADC_CLK_ENABLE();
	__HAL_RCC_ADC_CONFIG(RCC_ADCCLKSOURCE_SYSCLK);
	hadc.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
	hadc.Init.ScanConvMode = ADC_SCAN_DISABLE;
	hadc.Init.ContinuousConvMode = DISABLE;
	hadc.Init.DiscontinuousConvMode = DISABLE;
	hadc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
	hadc.Init.LowPowerAutoWait = DISABLE;
	hadc.Init.DMAContinuousRequests = DISABLE;
	hadc.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
	hadc.Init.OversamplingMode = DISABLE;
#endif
	hadc.Init.Resolution = ADC_RESOLUTION_12B;
	hadc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
	hadc.Init.NbrOfConversion = 1;
	hadc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
	hadc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
	if (HAL_ADC_Init(&hadc) != HAL_OK) return -1;
#if FAMILY_L4
	if (HAL_ADCEx_Calibration_Start(&hadc, ADC_SINGLE_ENDED) != HAL_OK) return -1;
#endif
	adc_up = 1;
	return 0;
}

int hal_adc_read(hal_pin_t pin) {
	ADC_ChannelConfTypeDef c;
	int n = adc_chan_num(pin), v;

	if (n < 0 || !adc_up) return -1;
	c.Channel = adc_chan_macro(n);
#if FAMILY_F4
	c.Rank = 1;
	c.SamplingTime = ADC_SAMPLETIME_144CYCLES;
	c.Offset = 0;
#else
	c.Rank = ADC_REGULAR_RANK_1;
	c.SamplingTime = ADC_SAMPLETIME_47CYCLES_5;
	c.SingleDiff = ADC_SINGLE_ENDED;
	c.OffsetNumber = ADC_OFFSET_NONE;
	c.Offset = 0;
#endif
	if (HAL_ADC_ConfigChannel(&hadc, &c) != HAL_OK) return -1;
	if (HAL_ADC_Start(&hadc) != HAL_OK) return -1;
	if (HAL_ADC_PollForConversion(&hadc, 10) != HAL_OK) {
		HAL_ADC_Stop(&hadc);
		return -1;
	}
	v = (int)HAL_ADC_GetValue(&hadc);
	HAL_ADC_Stop(&hadc);
	return v;
}

/* ------------------------------------------------------------------ UART (port = numero de USART/UART) */

#define UART_PORTS 7
static UART_HandleTypeDef huart[UART_PORTS];
static uint8_t uart_up[UART_PORTS];

static USART_TypeDef *uart_inst(uint8_t port) {
	switch (port) {
	case 1: return USART1;
#ifdef USART2
	case 2: return USART2;
#endif
#ifdef USART3
	case 3: return USART3;
#endif
#ifdef UART4
	case 4: return UART4;
#endif
#ifdef UART5
	case 5: return UART5;
#endif
#ifdef USART6
	case 6: return USART6;
#endif
	default: return NULL;
	}
}

static void uart_clock(uint8_t port) {
	switch (port) {
	case 1: __HAL_RCC_USART1_CLK_ENABLE(); break;
#ifdef USART2
	case 2: __HAL_RCC_USART2_CLK_ENABLE(); break;
#endif
#ifdef USART3
	case 3: __HAL_RCC_USART3_CLK_ENABLE(); break;
#endif
#ifdef UART4
	case 4: __HAL_RCC_UART4_CLK_ENABLE(); break;
#endif
#ifdef UART5
	case 5: __HAL_RCC_UART5_CLK_ENABLE(); break;
#endif
#ifdef USART6
	case 6: __HAL_RCC_USART6_CLK_ENABLE(); break;
#endif
	default: break;
	}
}

static uint32_t uart_af(uint8_t port, hal_pin_t pin) {
#if FAMILY_F4
	(void)pin;
	return (port >= 4) ? 8U : 7U;			/* UART4, UART5, USART6 = AF8; USART1..3 = AF7 */
#else
	(void)port;
	return (pin == HAL_PIN('A', 15)) ? 3U : 7U;	/* USART2_RX en PA15 es AF3 (VCP del Nucleo-32) */
#endif
}

int hal_uart_init(uint8_t port, hal_pin_t tx, hal_pin_t rx, uint32_t baud) {
	UART_HandleTypeDef *h;

	if (port >= UART_PORTS || uart_inst(port) == NULL) return -1;
	h = &huart[port];
	uart_clock(port);
	pin_init(tx, GPIO_MODE_AF_PP, GPIO_PULLUP, GPIO_SPEED_FREQ_VERY_HIGH, uart_af(port, tx));
	if (rx != HAL_PIN_NONE) pin_init(rx, GPIO_MODE_AF_PP, GPIO_PULLUP, GPIO_SPEED_FREQ_VERY_HIGH, uart_af(port, rx));
	h->Instance = uart_inst(port);
	h->Init.BaudRate = baud;
	h->Init.WordLength = UART_WORDLENGTH_8B;
	h->Init.StopBits = UART_STOPBITS_1;
	h->Init.Parity = UART_PARITY_NONE;
	h->Init.Mode = (rx != HAL_PIN_NONE) ? UART_MODE_TX_RX : UART_MODE_TX;
	h->Init.HwFlowCtl = UART_HWCONTROL_NONE;
	h->Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(h) != HAL_OK) return -1;
	uart_up[port] = 1;
	return 0;
}

int hal_uart_write(uint8_t port, const uint8_t *data, uint16_t len) {
	if (port >= UART_PORTS || !uart_up[port]) return -1;
	return (HAL_UART_Transmit(&huart[port], (uint8_t *)data, len, 200) == HAL_OK) ? 0 : -1;
}

int hal_uart_read(uint8_t port, uint8_t *byte) {
	UART_HandleTypeDef *h;

	if (port >= UART_PORTS || !uart_up[port]) return -1;
	h = &huart[port];
	if (__HAL_UART_GET_FLAG(h, UART_FLAG_ORE)) __HAL_UART_CLEAR_OREFLAG(h);
	if (!__HAL_UART_GET_FLAG(h, UART_FLAG_RXNE)) return 0;
#if FAMILY_F4
	*byte = (uint8_t)(h->Instance->DR & 0xFFU);
#else
	*byte = (uint8_t)(h->Instance->RDR & 0xFFU);
#endif
	return 1;
}
