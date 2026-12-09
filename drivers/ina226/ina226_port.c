#include "ina226_port.h"

/* libdriver no lleva contexto en los callbacks: un solo INA226 por firmware */
static i2c_dev_t *cur;

static uint8_t port_iic_init(void) { return 0; }
static uint8_t port_iic_deinit(void) { return 0; }

/* libdriver pasa la direccion de 8 bits (7 bits << 1) */
static uint8_t port_iic_read(uint8_t addr, uint8_t reg, uint8_t *buf, uint16_t len) {
	return (uint8_t)(hal_i2c_reg_read(cur->bus, (uint8_t)(addr >> 1), reg, buf, len) != 0);
}

static uint8_t port_iic_write(uint8_t addr, uint8_t reg, uint8_t *buf, uint16_t len) {
	return (uint8_t)(hal_i2c_reg_write(cur->bus, (uint8_t)(addr >> 1), reg, buf, len) != 0);
}

static void port_delay_ms(uint32_t ms) { hal_delay_ms(ms); }
static void port_debug_print(const char *const fmt, ...) { (void)fmt; }
static void port_receive_callback(uint8_t type) { (void)type; }

int ina226_port_init(ina226_port_t *p, uint8_t bus, double shunt_ohm) {
	uint16_t cal;

	p->dev.bus = bus;
	p->dev.addr = 0x40;
	cur = &p->dev;
	DRIVER_INA226_LINK_INIT(&p->h, ina226_handle_t);
	DRIVER_INA226_LINK_IIC_INIT(&p->h, port_iic_init);
	DRIVER_INA226_LINK_IIC_DEINIT(&p->h, port_iic_deinit);
	DRIVER_INA226_LINK_IIC_READ(&p->h, port_iic_read);
	DRIVER_INA226_LINK_IIC_WRITE(&p->h, port_iic_write);
	DRIVER_INA226_LINK_DELAY_MS(&p->h, port_delay_ms);
	DRIVER_INA226_LINK_DEBUG_PRINT(&p->h, port_debug_print);
	DRIVER_INA226_LINK_RECEIVE_CALLBACK(&p->h, port_receive_callback);

	if (ina226_set_addr_pin(&p->h, INA226_ADDRESS_0) != 0) return -1;
	if (ina226_set_resistance(&p->h, shunt_ohm) != 0) return -1;
	if (ina226_init(&p->h) != 0) return -1;
	if (ina226_set_average_mode(&p->h, INA226_AVG_16) != 0) return -1;
	if (ina226_set_bus_voltage_conversion_time(&p->h, INA226_CONVERSION_TIME_1P1_MS) != 0) return -1;
	if (ina226_set_shunt_voltage_conversion_time(&p->h, INA226_CONVERSION_TIME_1P1_MS) != 0) return -1;
	if (ina226_set_mode(&p->h, INA226_MODE_SHUNT_BUS_VOLTAGE_CONTINUOUS) != 0) return -1;
	if (ina226_calculate_calibration(&p->h, &cal) != 0) return -1;
	return ina226_set_calibration(&p->h, cal) != 0 ? -1 : 0;
}

int ina226_port_read(ina226_port_t *p, float *bus_mv, float *current_ma) {
	uint16_t bus_raw;
	int16_t cur_raw;

	cur = &p->dev;
	if (ina226_read_bus_voltage(&p->h, &bus_raw, bus_mv) != 0) return -1;
	return ina226_read_current(&p->h, &cur_raw, current_ma) != 0 ? -1 : 0;
}
