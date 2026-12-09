#ifndef NET_H
#define NET_H

#include <stdint.h>
#include "lwip/netif.h"

enum net_mode {
	NET_MODE_DHCP,
	NET_MODE_STATIC,
	NET_MODE_FALLBACK
};

extern struct netif gnetif;

void net_init(void);
void net_poll(void);
int net_ready(void);
enum net_mode net_mode(void);
const char *net_mode_name(void);
const char *net_mac_string(void);
void net_toggle_mode(void);
uint32_t net_uptime_s(void);

#endif
