#include "stm32f4xx_hal.h"
#include "board.h"
#include "log.h"
#include "net.h"
#include "rtc.h"

static void clock_config(void);

void SysTick_Handler(void) {
	HAL_IncTick();
}

int main(void) {
	HAL_Init();
	clock_config();
	board_init();
	log_init();
	log_printf("nucleo-net-demo: %s %s", __DATE__, __TIME__);
	rtc_start();
	net_init();
	for (;;) {
		net_poll();
	}
}

/* HSE 8 MHz (ST-LINK MCO, bypass) -> PLL -> 168 MHz; APB1 42 MHz, APB2 84 MHz */
static void clock_config(void) {
	RCC_OscInitTypeDef osc = {0};
	RCC_ClkInitTypeDef clk = {0};

	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
	osc.HSEState = RCC_HSE_BYPASS;
	osc.PLL.PLLState = RCC_PLL_ON;
	osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
	osc.PLL.PLLM = 8;
	osc.PLL.PLLN = 336;
	osc.PLL.PLLP = RCC_PLLP_DIV2;
	osc.PLL.PLLQ = 7;
	if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
		for (;;) {
		}
	}

	clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
	clk.APB1CLKDivider = RCC_HCLK_DIV4;
	clk.APB2CLKDivider = RCC_HCLK_DIV2;
	if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK) {
		for (;;) {
		}
	}
}
