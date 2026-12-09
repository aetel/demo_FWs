/* NUCLEO-L432KC (sin HSE): HSI16 -> PLL -> 80 MHz; AHB, APB1 y APB2 a 80 MHz.
 * hal_stm32.c supone PCLK1 = 80 MHz para el timing de I2C. */
#include "stm32l4xx_hal.h"

void hal_clock_config(void) {
	RCC_OscInitTypeDef osc = {0};
	RCC_ClkInitTypeDef clk = {0};

	osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	osc.HSIState = RCC_HSI_ON;
	osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	osc.PLL.PLLState = RCC_PLL_ON;
	osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
	osc.PLL.PLLM = 1;
	osc.PLL.PLLN = 10;		/* 16 MHz * 10 = 160 MHz VCO */
	osc.PLL.PLLP = RCC_PLLP_DIV7;
	osc.PLL.PLLQ = RCC_PLLQ_DIV2;
	osc.PLL.PLLR = RCC_PLLR_DIV2;	/* SYSCLK = 80 MHz */
	if (HAL_RCC_OscConfig(&osc) != HAL_OK) for (;;) {}

	clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
	clk.APB1CLKDivider = RCC_HCLK_DIV1;
	clk.APB2CLKDivider = RCC_HCLK_DIV1;
	if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_4) != HAL_OK) for (;;) {}
}
