TARGETS := f429 l432
SRCS := main.c app.c
DRIVERS := console.c led.c input.c spi_bus.c gfx/gfx.c \
	display/st7565r.c display/st7920.c display/ssd1306.c display/st7735.c
