CPU := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFS := -DSTM32F429xx -DUSE_HAL_DRIVER -DHSE_VALUE=8000000U
HAL_DIR := $(THIRD_PARTY)/stm32f4xx-hal
DEV_DIR := $(THIRD_PARTY)/cmsis-device-f4
HAL_PREFIX := stm32f4xx_
HAL_MODS := hal hal_cortex hal_dma hal_dma_ex hal_exti hal_flash hal_flash_ex hal_flash_ramfunc hal_gpio hal_i2c hal_i2c_ex \
	hal_pwr hal_pwr_ex hal_rcc hal_rcc_ex hal_spi hal_uart hal_adc hal_adc_ex
LDSCRIPT := platform/f429/STM32F429ZITx_FLASH.ld
STARTUP := $(DEV_DIR)/Source/Templates/gcc/startup_stm32f429xx.s
SYSTEM := $(DEV_DIR)/Source/Templates/system_stm32f4xx.c
PLAT_SRCS := platform/stm32/hal_stm32.c platform/f429/clock.c
