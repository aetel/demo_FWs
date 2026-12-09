#include "sensors.h"
#include "board.h"
#include "console.h"
#include "spi_bus.h"
#include "lm75b.h"
#include "htu31d.h"
#include "bh1750.h"
#include "adxl34x.h"
#include "ms1s1.h"
#include "ina226/ina226_port.h"
#include "ms5607/ms5607.h"
#include "ltc2959/ltc2959.h"
#include "display/ssd1306.h"

#define INA226_ID		0x5449
#define LTC2959_ADDR7		0x63
#define LTC2959_RSENSE_OHM	0.05f

sensors_t sens;

static const spi_cfg_t ms1s1_spi = {MS1S1_SPI_BUS, MS1S1_SCK, MS1S1_MISO, HAL_PIN_NONE, 1000000, 0};

static ms5607_t baro;
static ltc2959_t gauge;
static ina226_port_t ina;
static ms1s1_t ms1s1;
static adxl34x_t adxl;
static i2c_dev_t d_lm75b = {I2C_BUS, LM75B_ADDR};
static i2c_dev_t d_htu31d = {I2C_BUS, HTU31D_ADDR_HIGH};
static i2c_dev_t d_ms5607 = {I2C_BUS, 0x76};
static i2c_dev_t d_ltc2959 = {I2C_BUS, LTC2959_ADDR7};
static i2c_dev_t d_bh1750 = {I2C_BUS, BH1750_ADDR_LOW};
static i2c_dev_t d_adxl = {I2C_BUS, ADXL34X_ADDR_ALT_LOW};

static int32_t scaled(float v, float k) {
	float x = v * k;

	return (int32_t)((x >= 0.0f) ? (x + 0.5f) : (x - 0.5f));
}

/* CRC-4 de la PROM del MS5607 (nota AN520 de TE) */
static int ms5607_prom_ok(const i2c_dev_t *d) {
	uint16_t prom[8], rem = 0, crc_read;
	uint8_t b[2], i, bit;

	for (i = 0; i < 8; i++) {
		if (i2c_dev_read(d, (uint8_t)(0xA0 | (i << 1)), b, 2) != 0) return 0;
		prom[i] = (uint16_t)((b[0] << 8) | b[1]);
	}
	crc_read = prom[7] & 0x000F;
	prom[7] &= 0xFF00;
	for (i = 0; i < 16; i++) {
		rem ^= (i & 1) ? (prom[i >> 1] & 0x00FF) : (prom[i >> 1] >> 8);
		for (bit = 0; bit < 8; bit++) {
			rem = (rem & 0x8000) ? (uint16_t)((rem << 1) ^ 0x3000) : (uint16_t)(rem << 1);
		}
	}
	return (((rem >> 12) & 0x000F) == crc_read);
}

static int is_ina226(uint8_t addr) {
	uint8_t b[2];

	return hal_i2c_reg_read(I2C_BUS, addr, 0xFE, b, 2) == 0 && (uint16_t)((b[0] << 8) | b[1]) == INA226_ID;
}

static int is_htu31d(uint8_t addr) {
	uint8_t s[4];

	return hal_i2c_reg_read(I2C_BUS, addr, 0x0A, s, 4) == 0 && htu31d_crc8(s, 3) == s[3];
}

static void found(uint8_t addr, const char *what) {
	console_printf("[scan] I2C 0x%02X  %s\r\n", addr, what);
}

static void identify(uint8_t a) {
	uint8_t id;

	switch (a) {
	case 0x1D:
	case 0x53:
		d_adxl.addr = a;
		adxl34x_attach_i2c(&adxl, I2C_BUS, a);
		if (adxl34x_read_id(&adxl, &id) == 0 && (id == 0xE5 || id == 0xE6)) {
			sens.adxl = 1;
			found(a, "ADXL34x acelerometro (DEVID ok)");
		} else {
			found(a, "responde, pero no es un ADXL34x");
		}
		break;
	case 0x23:
		sens.bh1750 = 1;
		found(a, "BH1750 sensor de luz");
		break;
	case 0x3C:
		sens.oled = 1;
		found(a, "SSD1306 OLED 128x64");
		break;
	case 0x40:
	case 0x41:
		if (is_ina226(a)) {
			sens.ina226 = (a == 0x40);
			found(a, (a == 0x40) ? "INA226 monitor de corriente (ID 0x5449)" : "INA226 en 0x41 (la demo lo usa en 0x40)");
		} else if (is_htu31d(a)) {
			sens.htu31d = 1;
			d_htu31d.addr = a;
			found(a, "HTU31D temperatura y humedad (serie con CRC ok)");
		} else {
			found(a, "responde, pero no es INA226 ni HTU31D");
		}
		break;
	case 0x48:
		sens.lm75b = 1;
		found(a, "LM75B sensor de temperatura");
		break;
	case 0x63:
		sens.ltc2959 = 1;
		found(a, "LTC2959 medidor de bateria");
		break;
	case 0x76:
	case 0x77:
		d_ms5607.addr = a;
		if (ms5607_prom_ok(&d_ms5607)) {
			sens.ms5607 = 1;
			found(a, "MS5607 barometro (PROM con CRC-4 ok)");
		} else {
			found(a, "responde, pero la PROM del MS5607 no cuadra");
		}
		break;
	default:
		found(a, "dispositivo desconocido");
		break;
	}
}

void sensors_scan(void) {
	uint8_t a, n = 0;
	int32_t p, t;

	console_printf("[scan] I2C%d: buscando 0x08..0x77\r\n", I2C_BUS + 1);
	for (a = 0x08; a <= 0x77; a++) {
		if (hal_i2c_probe(I2C_BUS, a) == 0) {
			n++;
			identify(a);
		}
	}
	console_printf("[scan] I2C: %u dispositivos\r\n", n);

	console_printf("[scan] LCD ST7565R 128x32 por SPI: solo escritura, no se puede comprobar; se usa\r\n");
	ms1s1_init(&ms1s1, MS1S1_SPI_BUS, MS1S1_CS);
	if (spi_bus_use(&ms1s1_spi) == 0 && ms1s1_read(&ms1s1, &p, &t) == 0) {
		sens.ms1s1 = 1;
		console_printf("[scan] SPI MS1S1 presion: trama valida\r\n");
	} else {
		console_printf("[scan] SPI MS1S1: sin respuesta\r\n");
	}
	console_printf("[scan] GPIO encoder y joystick: no detectables, usalos para probarlos\r\n");

	if (sens.ina226 && ina226_port_init(&ina, I2C_BUS, 0.1) != 0) {
		sens.ina226 = 0;
		console_printf("[scan] INA226: fallo al configurarlo\r\n");
	}
	if (sens.htu31d && htu31d_init(&d_htu31d) != 0) {
		sens.htu31d = 0;
		console_printf("[scan] HTU31D: fallo al iniciarlo\r\n");
	}
	if (sens.ms5607) {
		baro.read = i2c_dev_cb_read;
		baro.write = i2c_dev_cb_write;
		baro.delay_ms = i2c_dev_cb_delay_ms;
		baro.handle = &d_ms5607;
		if (ms5607_init(&baro) != 0) {
			sens.ms5607 = 0;
			console_printf("[scan] MS5607: fallo al iniciarlo\r\n");
		}
	}
	if (sens.ltc2959) {
		gauge.read = i2c_dev_cb_read;
		gauge.write = i2c_dev_cb_write;
		gauge.handle = &d_ltc2959;
		gauge.rsense = LTC2959_RSENSE_OHM;
		if (ltc2959_init(&gauge) != 0) {
			sens.ltc2959 = 0;
			console_printf("[scan] LTC2959: fallo al iniciarlo\r\n");
		}
	}
	if (sens.bh1750 && bh1750_init(&d_bh1750) != 0) {
		sens.bh1750 = 0;
		console_printf("[scan] BH1750: fallo al iniciarlo\r\n");
	}
	if (sens.adxl && adxl34x_init(&adxl) != 0) {
		sens.adxl = 0;
		console_printf("[scan] ADXL34x: fallo al iniciarlo\r\n");
	}
	console_printf("[scan] LM75B %s, INA226 %s, HTU31D %s, MS5607 %s, LTC2959 %s, MS1S1 %s, BH1750 %s, ADXL %s, OLED %s\r\n",
		sens.lm75b ? "ok" : "NO", sens.ina226 ? "ok" : "NO", sens.htu31d ? "ok" : "NO", sens.ms5607 ? "ok" : "NO",
		sens.ltc2959 ? "ok" : "NO", sens.ms1s1 ? "ok" : "NO", sens.bh1750 ? "ok" : "NO", sens.adxl ? "ok" : "NO",
		sens.oled ? "ok" : "NO");
}

int sensors_ina226(int32_t *mv, int32_t *ma_x10) {
	float v, i;

	if (!sens.ina226 || ina226_port_read(&ina, &v, &i) != 0) return -1;
	*mv = scaled(v, 1.0f);
	*ma_x10 = scaled(i, 10.0f);
	return 0;
}

int sensors_lm75b(int32_t *mdeg) {
	return sens.lm75b ? lm75b_read_mdeg(&d_lm75b, mdeg) : -1;
}

int sensors_htu31d(int32_t *mdeg, int32_t *mrh) {
	return sens.htu31d ? htu31d_read(&d_htu31d, mdeg, mrh) : -1;
}

int sensors_ms5607(int32_t *centi_deg, int32_t *centi_mbar) {
	uint32_t d1, d2;
	float t, p;

	if (!sens.ms5607 || ms5607_read_raw(&baro, &d1, &d2) != 0) return -1;
	ms5607_convert(&baro, d1, d2, &t, &p);
	*centi_deg = scaled(t, 100.0f);
	*centi_mbar = scaled(p, 100.0f);
	return 0;
}

int sensors_ltc2959(int32_t *mv, int32_t *ma, int32_t *deci_deg, int32_t *uah) {
	float v, i, t, q;

	if (!sens.ltc2959) return -1;
	if (ltc2959_read_voltage(&gauge, &v) != 0 || ltc2959_read_current(&gauge, &i) != 0 ||
	    ltc2959_read_temperature(&gauge, &t) != 0 || ltc2959_read_charge(&gauge, &q) != 0) return -1;
	*mv = scaled(v, 1000.0f);
	*ma = scaled(i, 1000.0f);
	*deci_deg = scaled(t, 10.0f);
	*uah = scaled(q, 1000000.0f);
	return 0;
}

int sensors_ms1s1(int32_t *psi_x10, int32_t *temp_x10) {
	if (!sens.ms1s1 || spi_bus_use(&ms1s1_spi) != 0) return -1;
	return ms1s1_read(&ms1s1, psi_x10, temp_x10);
}

int sensors_bh1750(int32_t *lux_x10) {
	return sens.bh1750 ? bh1750_read_lux_x10(&d_bh1750, lux_x10) : -1;
}

int sensors_adxl(int32_t *x_mg, int32_t *y_mg, int32_t *z_mg) {
	return sens.adxl ? adxl34x_read_mg(&adxl, x_mg, y_mg, z_mg) : -1;
}
