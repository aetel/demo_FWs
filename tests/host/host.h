#ifndef HOST_H
#define HOST_H

#include "hal.h"

extern void (*host_on_ms)(uint32_t t);
void host_advance(uint32_t ms);
int host_pin(hal_pin_t p);
int host_pin_configured(hal_pin_t p);
void host_pin_set(hal_pin_t p, int level);
extern int host_adc[256];
extern uint8_t oled_ram[8][128];
extern int oled_frames, lcd_frames, spi_bytes, spi_inits;
extern uint8_t lcd_ram[4][128];
extern hal_pin_t host_cs_lcd, host_a0_lcd, host_cs_ms1s1;
extern double bh_lux;
extern int adxl_x, adxl_y, adxl_z;
void host_dump(const uint8_t *buf, int w, int h);

#endif
