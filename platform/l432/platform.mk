CPU := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFS := -DSTM32L432xx -DUSE_HAL_DRIVER
HAL_DIR := $(THIRD_PARTY)/stm32l4xx-hal
DEV_DIR := $(THIRD_PARTY)/cmsis-device-l4
HAL_PREFIX := stm32l4xx_
HAL_MODS := hal hal_cortex hal_dma hal_dma_ex hal_flash hal_flash_ex hal_flash_ramfunc hal_gpio hal_i2c hal_i2c_ex \
	hal_pwr hal_pwr_ex hal_rcc hal_rcc_ex hal_spi hal_spi_ex hal_uart hal_uart_ex hal_adc hal_adc_ex
LDSCRIPT := platform/l432/STM32L432KCUx_FLASH.ld
STARTUP := $(DEV_DIR)/Source/Templates/gcc/startup_stm32l432xx.s
SYSTEM := $(DEV_DIR)/Source/Templates/system_stm32l4xx.c
PLAT_SRCS := platform/stm32/hal_stm32.c platform/l432/clock.c
