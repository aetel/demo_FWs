#ifndef ETHERNETIF_H
#define ETHERNETIF_H

#include "lwip/netif.h"

err_t ethernetif_init(struct netif *netif);
void ethernetif_input(struct netif *netif);
void ethernetif_check_link(struct netif *netif);
extern const uint8_t eth_mac[6];

#endif
