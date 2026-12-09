/* HAL de PC para probar apps y drivers sin hardware: reloj simulado, GPIO, consola en stdout y modelos en C de
 * los chips I2C/SPI (misma logica que sensors.rs del emulador). Cada test enlaza esto + el proyecto real. */
#include "hal.h"
#include "host.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- tiempo y GPIO ---------------- */
static uint32_t now_ms;
static void (*tick_cb)(void);
static uint8_t gpio_level[256], gpio_mode[256], gpio_cfg[256];
static uint32_t gpio_writes;

void (*host_on_ms)(uint32_t t);

static void advance(uint32_t ms) {
	while (ms--) {
		now_ms++;
		if (host_on_ms) host_on_ms(now_ms);
		if (tick_cb) tick_cb();
	}
}

void hal_init(void) {}
uint32_t hal_millis(void) { return now_ms; }
void hal_delay_ms(uint32_t ms) { advance(ms); }
void hal_delay_us(uint32_t us) { (void)us; }
void hal_tick_hook(void (*cb)(void)) { tick_cb = cb; }
void host_advance(uint32_t ms) { advance(ms); }

void hal_gpio_config(hal_pin_t p, hal_gpio_mode_t m) {
	gpio_cfg[p] = 1;
	gpio_mode[p] = (uint8_t)m;
	if (m == HAL_GPIO_IN_PULLUP) gpio_level[p] = 1;
	if (m == HAL_GPIO_IN_PULLDOWN) gpio_level[p] = 0;
}
void hal_gpio_write(hal_pin_t p, int l) {
	gpio_level[p] = (uint8_t)(l != 0);
	gpio_writes++;
}
int hal_gpio_read(hal_pin_t p) { return gpio_level[p]; }
int host_pin(hal_pin_t p) { return gpio_level[p]; }
int host_pin_configured(hal_pin_t p) { return gpio_cfg[p]; }
void host_pin_set(hal_pin_t p, int l) { gpio_level[p] = (uint8_t)(l != 0); }

/* ---------------- consola ---------------- */
int hal_uart_init(uint8_t port, hal_pin_t tx, hal_pin_t rx, uint32_t baud) { (void)port; (void)tx; (void)rx; (void)baud; return 0; }
int hal_uart_write(uint8_t port, const uint8_t *d, uint16_t n) {
	(void)port;
	printf("  [uart t=%6u] ", now_ms);
	fwrite(d, 1, n, stdout);
	return 0;
}
int hal_uart_read(uint8_t port, uint8_t *b) { (void)port; (void)b; return 0; }

/* ---------------- ADC ---------------- */
int host_adc[256];
int hal_adc_init(hal_pin_t p) { (void)p; return 0; }
int hal_adc_read(hal_pin_t p) { return host_adc[p]; }

/* ---------------- chips I2C ---------------- */
double ina_v = 5.0, ina_i = 0.509, lm_t = 25.0, htu_t = 25.0, htu_h = 50.0, ms_t = 20.0, ms_p = 1013.25;
double ltc_v = 12.0, ltc_i = 0.5, ltc_t = 25.0, msp_psi = 50.0, msp_t = 25.0, bh_lux = 250.0;
int adxl_x = 0, adxl_y = 0, adxl_z = 256;	/* cuentas (256 = 1 g) */
int host_present[16] = {0x23, 0x3C, 0x40, 0x41, 0x48, 0x53, 0x63, 0x76, -1};
static uint8_t out[16];
static int outn, outp;
static uint16_t i_conf = 0x4127, i_cal;
static uint32_t acr = 0x80000000u;
static uint8_t ltc_regs[0x30], ltc_ptr, adxl_regs[0x40];
static uint32_t ms_adc;
static const uint16_t C[6] = {46372, 43981, 29059, 27842, 31553, 28165};

uint8_t oled_ram[8][128];
int oled_page, oled_frames;

static uint8_t crc8(const uint8_t *d, int n) { uint8_t c = 0; for (int i = 0; i < n; i++) { c ^= d[i]; for (int k = 0; k < 8; k++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1); } return c; }
static uint16_t crc4(uint16_t *p0) { uint16_t p[8], rem = 0; memcpy(p, p0, 16); p[7] &= 0xff00; for (int c = 0; c < 16; c++) { rem ^= (c & 1) ? (p[c >> 1] & 0xff) : (p[c >> 1] >> 8); for (int b = 0; b < 8; b++) rem = (rem & 0x8000) ? (uint16_t)((rem << 1) ^ 0x3000) : (uint16_t)(rem << 1); } return (rem >> 12) & 0xf; }
static long long ms_d2(void) { long long T = llround(ms_t * 100); return ((long long)C[4] << 8) + ((T - 2000) * (1LL << 23)) / C[5]; }
static long long ms_d1(void) { long long dt = ms_d2() - ((long long)C[4] << 8), off = ((long long)C[1] << 17) + ((C[3] * dt) >> 6), sens = ((long long)C[0] << 16) + ((C[2] * dt) >> 7), p = llround(ms_p * 100); return (((p << 15) + off) * (1LL << 21)) / sens; }

static int present(int a) { for (int i = 0; host_present[i] >= 0; i++) if (host_present[i] == a) return 1; return 0; }

static void dev_write(int a, const uint8_t *b, int n) {
	outn = 0; outp = 0;
	if (a == 0x3C) {
		/* modo de direccionamiento horizontal: la columna avanza y al llegar a 128 pasa a la pagina siguiente */
		static int col;
		if (b[0] == 0x00 && n >= 7 && b[1] == 0x21) { oled_page = 0; col = 0; }
		if (b[0] == 0x40) {
			for (int i = 1; i < n; i++) {
				oled_ram[oled_page][col++] = b[i];
				if (col == 128) { col = 0; oled_page = (oled_page + 1) % 8; if (oled_page == 0) oled_frames++; }
			}
		}
		return; }
	if (a == 0x23) return;
	if (a == 0x53) { for (int i = 1; i < n; i++) adxl_regs[(b[0] + i - 1) & 0x3f] = b[i]; return; }
	if (a == 0x40) { uint16_t v = (uint16_t)((b[1] << 8) | b[2]); if (n >= 3 && b[0] == 0) i_conf = (v & 0x8000) ? 0x4127 : v; if (n >= 3 && b[0] == 5) i_cal = v; return; }
	if (a == 0x41) {
		uint16_t t = (uint16_t)llround((htu_t + 40) / 165 * 65535), h = (uint16_t)llround(htu_h / 100 * 65535);
		if (b[0] == 0x00) { out[0] = t >> 8; out[1] = (uint8_t)t; out[2] = crc8(out, 2); out[3] = h >> 8; out[4] = (uint8_t)h; out[5] = crc8(out + 3, 2); outn = 6; }
		else if (b[0] == 0x0A) { out[0] = 0; out[1] = 0x31; out[2] = 0xd0; out[3] = crc8(out, 3); outn = 4; }
		return; }
	if (a == 0x76) {
		uint8_t c = b[0];
		if (c >= 0x40 && c <= 0x4f) ms_adc = (uint32_t)ms_d1(); else if (c >= 0x50 && c <= 0x5f) ms_adc = (uint32_t)ms_d2();
		else if (c == 0) { out[0] = ms_adc >> 16; out[1] = ms_adc >> 8; out[2] = (uint8_t)ms_adc; outn = 3; }
		else if (c >= 0xa0 && c <= 0xae) { uint16_t prom[8] = {0, C[0], C[1], C[2], C[3], C[4], C[5], 0}; prom[7] = crc4(prom); uint16_t w = prom[(c - 0xa0) >> 1]; out[0] = w >> 8; out[1] = (uint8_t)w; outn = 2; }
		return; }
	if (a == 0x63) {
		ltc_ptr = b[0]; for (int i = 1; i < n; i++, ltc_ptr++) { if (ltc_ptr >= 3 && ltc_ptr <= 6) { int sh = (6 - ltc_ptr) * 8; acr = (acr & ~(0xffu << sh)) | ((uint32_t)b[i] << sh); } else ltc_regs[ltc_ptr] = b[i]; } return; }
}
static uint8_t ltc_reg(uint8_t r) {
	uint16_t volt = (uint16_t)llround(ltc_v / 62.6 * 65536); int16_t cur = (int16_t)llround(ltc_i * 0.05 / 0.0975 * 32768); uint16_t temp = (uint16_t)llround((ltc_t + 273.15) / 825 * 65536);
	if (r == 3) { if (!(ltc_regs[2] & 8)) acr += (uint32_t)llround(ltc_i / 3600.0 / 533e-9); return acr >> 24; }
	if (r >= 4 && r <= 6) return acr >> ((6 - r) * 8);
	switch (r) { case 0x0f: return volt >> 8; case 0x10: return (uint8_t)volt; case 0x19: return (uint16_t)cur >> 8; case 0x1a: return (uint8_t)cur; case 0x23: return temp >> 8; case 0x24: return (uint8_t)temp; }
	return ltc_regs[r];
}
static uint16_t ina_reg(uint8_t p) {
	int16_t shunt = (int16_t)llround(ina_i * 0.1 / 2.5e-6); uint16_t bus = (uint16_t)llround(ina_v / 1.25e-3); int16_t cur = (int16_t)((int)shunt * i_cal / 2048);
	switch (p) { case 0: return i_conf; case 1: return (uint16_t)shunt; case 2: return bus; case 4: return (uint16_t)cur; case 5: return i_cal; case 0xfe: return 0x5449; case 0xff: return 0x2260; } return 0;
}

int hal_i2c_init(uint8_t bus, hal_pin_t scl, hal_pin_t sda, uint32_t hz) { (void)bus; (void)scl; (void)sda; (void)hz; return 0; }
int hal_i2c_probe(uint8_t bus, uint8_t a) { (void)bus; return present(a) ? 0 : -1; }
int hal_i2c_reg_read(uint8_t bus, uint8_t a, uint8_t reg, uint8_t *buf, uint16_t len) {
	(void)bus; if (!present(a)) return -1;
	if (a == 0x40) { uint16_t v = ina_reg(reg); buf[0] = v >> 8; buf[1] = (uint8_t)v; return 0; }
	if (a == 0x48) { uint16_t v = (uint16_t)(((int16_t)llround(lm_t / 0.125) << 5) & 0xffe0); buf[0] = v >> 8; buf[1] = (uint8_t)v; return 0; }
	if (a == 0x53) {
		if (reg == 0x00) { buf[0] = 0xE5; return 0; }
		if (reg == 0x32) { int v[3] = {adxl_x, adxl_y, adxl_z}; for (int i = 0; i < 3; i++) { buf[2 * i] = (uint8_t)v[i]; buf[2 * i + 1] = (uint8_t)(v[i] >> 8); } return 0; }
		for (int i = 0; i < len; i++) { buf[i] = adxl_regs[(reg + i) & 0x3f]; } return 0; }
	dev_write(a, &reg, 1);
	for (int i = 0; i < len; i++) buf[i] = (outp < outn) ? out[outp++] : 0xff;
	if (a == 0x63) for (int i = 0; i < len; i++) buf[i] = ltc_reg(ltc_ptr++);
	return 0;
}
int hal_i2c_write(uint8_t bus, uint8_t a, const uint8_t *d, uint16_t len) {
	(void)bus; if (!present(a)) return -1;
	dev_write(a, d, len); return 0;
}
int hal_i2c_reg_write(uint8_t bus, uint8_t a, uint8_t reg, const uint8_t *d, uint16_t len) {
	uint8_t f[200]; f[0] = reg; if (len) memcpy(f + 1, d, len);
	return hal_i2c_write(bus, a, f, (uint16_t)(len + 1));
}
int hal_i2c_read(uint8_t bus, uint8_t a, uint8_t *buf, uint16_t len) {
	(void)bus; if (!present(a)) return -1;
	if (a == 0x23) { uint16_t r = (uint16_t)llround(bh_lux * 1.2); buf[0] = r >> 8; buf[1] = (uint8_t)r; return 0; }
	for (int i = 0; i < len; i++) buf[i] = (outp < outn) ? out[outp++] : 0xff;
	return 0;
}

/* ---------------- SPI: captura de pantallas y MS1S1 ---------------- */
hal_pin_t host_cs_lcd = HAL_PIN_NONE, host_a0_lcd = HAL_PIN_NONE, host_cs_ms1s1 = HAL_PIN_NONE;
uint8_t lcd_ram[4][128];
int lcd_page, lcd_frames, spi_bytes, spi_inits;
uint32_t last_spi_hz; uint8_t last_spi_mode;

int hal_spi_init(uint8_t bus, hal_pin_t sck, hal_pin_t miso, hal_pin_t mosi, uint32_t hz, uint8_t mode) {
	(void)bus; (void)sck; (void)miso; (void)mosi; spi_inits++; last_spi_hz = hz; last_spi_mode = mode; return 0;
}
int hal_spi_transfer(uint8_t bus, const uint8_t *tx, uint8_t *rx, uint16_t len) {
	(void)bus;
	spi_bytes += len;
	if (host_cs_ms1s1 != HAL_PIN_NONE && gpio_level[host_cs_ms1s1] == 0 && rx) {
		uint32_t pr = (uint32_t)llround(1000 + msp_psi / 100 * 14000), tr = (uint32_t)llround((msp_t + 50) / 200 * 2047);
		uint32_t f = (pr << 16) | (tr << 5);
		for (int i = 0; i < len && i < 4; i++) rx[i] = (uint8_t)(f >> (24 - 8 * i));
		return 0;
	}
	if (host_cs_lcd != HAL_PIN_NONE && gpio_level[host_cs_lcd] == 0 && tx) {
		for (int i = 0; i < len; i++) {
			if (gpio_level[host_a0_lcd] == 0) {
				if ((tx[i] & 0xF0) == 0xB0) { lcd_page = tx[i] & 3; if (lcd_page == 0) lcd_frames++; }
			} else {
				static int col; if (i == 0) col = 0;
				lcd_ram[lcd_page][col++ & 127] = tx[i];
			}
		}
	}
	if (rx && !tx) memset(rx, 0xFF, len);
	return 0;
}

/* ---------------- volcado ASCII de una pagina de pantalla ---------------- */
void host_dump(const uint8_t *buf, int w, int h) {
	for (int y = 0; y < h; y += 2) {
		for (int x = 0; x < w; x++) {
			int a = (buf[(y / 8) * w + x] >> (y % 8)) & 1, b = (buf[((y + 1) / 8) * w + x] >> ((y + 1) % 8)) & 1;
			putchar(a && b ? '#' : a ? '"' : b ? ',' : ' ');
		}
		putchar('\n');
	}
}
