TARGETS := f429 l432
SRCS := main.c app.c sensors.c
DRIVERS := console.c led.c input.c i2c_dev.c spi_bus.c lm75b.c htu31d.c bh1750.c adxl34x.c ms1s1.c \
	gfx/gfx.c display/st7565r.c display/ssd1306.c \
	ina226/ina226_port.c ina226/driver_ina226.c ms5607/ms5607.c ltc2959/ltc2959.c
