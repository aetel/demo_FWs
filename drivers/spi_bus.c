#include "spi_bus.h"

#define MAX_BUSES 6

static const spi_cfg_t *active[MAX_BUSES];

int spi_bus_use(const spi_cfg_t *c) {
	if (c->bus >= MAX_BUSES) return -1;
	if (active[c->bus] == c) return 0;
	if (hal_spi_init(c->bus, c->sck, c->miso, c->mosi, c->hz, c->mode) != 0) return -1;
	active[c->bus] = c;
	return 0;
}
