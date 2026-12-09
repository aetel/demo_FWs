#include "adxl34x.h"

#define REG_DEVID	0x00
#define REG_BW_RATE	0x2C
#define REG_POWER_CTL	0x2D
#define REG_DATA_FORMAT	0x31
#define REG_DATAX0	0x32
#define SPI_READ	0x80
#define SPI_MULTI	0x40

void adxl34x_attach_i2c(adxl34x_t *a, uint8_t bus, uint8_t addr7) {
	a->spi = 0;
	a->i2c.bus = bus;
	a->i2c.addr = addr7;
}

void adxl34x_attach_spi(adxl34x_t *a, uint8_t bus, hal_pin_t cs) {
	a->spi = 1;
	a->spi_bus = bus;
	a->cs = cs;
	hal_gpio_config(cs, HAL_GPIO_OUT);
	hal_gpio_write(cs, 1);
}

static int reg_read(adxl34x_t *a, uint8_t reg, uint8_t *buf, uint8_t len) {
	uint8_t cmd;
	int r;

	if (!a->spi) return i2c_dev_read(&a->i2c, reg, buf, len);
	cmd = (uint8_t)(SPI_READ | ((len > 1) ? SPI_MULTI : 0) | reg);
	hal_gpio_write(a->cs, 0);
	r = hal_spi_transfer(a->spi_bus, &cmd, NULL, 1);
	if (r == 0) r = hal_spi_transfer(a->spi_bus, NULL, buf, len);
	hal_gpio_write(a->cs, 1);
	return r;
}

static int reg_write(adxl34x_t *a, uint8_t reg, uint8_t val) {
	uint8_t f[2];
	int r;

	if (!a->spi) return i2c_dev_write(&a->i2c, reg, &val, 1);
	f[0] = reg;
	f[1] = val;
	hal_gpio_write(a->cs, 0);
	r = hal_spi_transfer(a->spi_bus, f, NULL, 2);
	hal_gpio_write(a->cs, 1);
	return r;
}

int adxl34x_read_id(adxl34x_t *a, uint8_t *id) {
	return reg_read(a, REG_DEVID, id, 1);
}

int adxl34x_init(adxl34x_t *a) {
	uint8_t id;

	if (adxl34x_read_id(a, &id) != 0) return -1;
	if (id != 0xE5 && id != 0xE6) return -1;
	if (reg_write(a, REG_BW_RATE, 0x0A) != 0) return -1;
	if (reg_write(a, REG_DATA_FORMAT, 0x08) != 0) return -1;	/* FULL_RES, +-2 g */
	return reg_write(a, REG_POWER_CTL, 0x08);			/* MEASURE */
}

int adxl34x_read_mg(adxl34x_t *a, int32_t *x, int32_t *y, int32_t *z) {
	uint8_t b[6];

	if (reg_read(a, REG_DATAX0, b, 6) != 0) return -1;
	/* 256 LSB/g en resolucion completa +-2 g */
	*x = (int32_t)(int16_t)((b[1] << 8) | b[0]) * 1000 / 256;
	*y = (int32_t)(int16_t)((b[3] << 8) | b[2]) * 1000 / 256;
	*z = (int32_t)(int16_t)((b[5] << 8) | b[4]) * 1000 / 256;
	return 0;
}
