#ifndef GFX_H
#define GFX_H

#include <stdint.h>

/* Framebuffer monocromo en formato de paginas (SSD1306/ST7565): buf[(y / 8) * w + x], bit (y % 8) = fila.
 * w * h / 8 bytes. Independiente del display: los drivers de pantalla lo envian con su flush. */
typedef struct {
	uint8_t *buf;
	uint16_t w, h;
} gfx_t;

#define GFX_BUF_SIZE(w, h)	((w) * (h) / 8)

void gfx_clear(gfx_t *g, uint8_t on);
void gfx_pixel(gfx_t *g, int x, int y, uint8_t on);
int gfx_get(const gfx_t *g, int x, int y);
void gfx_line(gfx_t *g, int x0, int y0, int x1, int y1, uint8_t on);
void gfx_rect(gfx_t *g, int x, int y, int w, int h, uint8_t fill, uint8_t on);
void gfx_bar(gfx_t *g, int x, int y, int w, int h, int percent);	/* barra horizontal 0..100 % con marco */

/* Fuente 5x7 (6 px de avance), escala 1..n. Devuelve la x final */
int gfx_text5x7(gfx_t *g, int x, int y, const char *s, int scale);
/* Fuente Arial 12x12 proporcional (la de la practica del LCD). Devuelve la x final */
int gfx_text_arial12(gfx_t *g, int x, int y, const char *s);
int gfx_width_arial12(const char *s);

/* Glifo 5x7 de c: 5 columnas, bit0 = fila superior (compartido con el TFT de color) */
const uint8_t *gfx_font5x7(char c);

#endif
