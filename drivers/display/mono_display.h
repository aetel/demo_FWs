#ifndef DRV_MONO_DISPLAY_H
#define DRV_MONO_DISPLAY_H

#include "hal.h"
#include "../gfx/gfx.h"

/* Pantalla monocroma generica: framebuffer + funcion de volcado. La app dibuja en fb con gfx_* y llama a mono_display_flush */
typedef struct mono_display {
	const char *name;
	gfx_t fb;
	int (*flush)(struct mono_display *d);
	void *drv;			/* contexto del driver (st7565r_t, ...) */
} mono_display_t;

static inline int mono_display_flush(mono_display_t *d) {
	return d->flush(d);
}

#endif /* DRV_MONO_DISPLAY_H */
