#include "net.h"
#include "net_app.h"
#include "board.h"
#include "config.h"
#include "ethernetif.h"
#include "log.h"
#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/init.h"
#include "lwip/apps/sntp.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include "stm32f4xx_hal.h"
#include <stdio.h>
#include <string.h>

#define IP4_ADDR_LIST(p, ...) IP4_ADDR(p, __VA_ARGS__)

struct netif gnetif;

static enum net_mode mode = NET_MODE_DHCP;
static uint32_t dhcp_since;
static uint32_t link_check_at;
static int sntp_running;
static int was_ready;
static char mac_text[13];
static uint32_t rng = 0x2545f491u;

void net_fatal(const char *msg, const char *file, int line) {
	log_printf("fatal: %s (%s:%d)", msg, file, line);
	for (;;) {
	}
}

uint32_t net_random(void) {
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng ^ HAL_GetTick();
}

u32_t sys_now(void) {
	return HAL_GetTick();
}

const char *net_mac_string(void) {
	return mac_text;
}

uint32_t net_uptime_s(void) {
	return HAL_GetTick() / 1000u;
}

enum net_mode net_mode(void) {
	return mode;
}

const char *net_mode_name(void) {
	static const char *const names[] = {"dhcp", "static", "static-fallback"};

	return names[mode];
}

int net_ready(void) {
	return netif_is_up(&gnetif) && netif_is_link_up(&gnetif) && !ip4_addr_isany_val(*netif_ip4_addr(&gnetif));
}

static void apply_static(void) {
	ip4_addr_t ip, mask, gw;

	IP4_ADDR_LIST(&ip, NET_STATIC_IP);
	IP4_ADDR_LIST(&mask, NET_STATIC_MASK);
	IP4_ADDR_LIST(&gw, NET_STATIC_GW);
	netif_set_addr(&gnetif, &ip, &mask, &gw);
	dns_setserver(0, &gw);
}

static void start_dhcp(void) {
	mode = NET_MODE_DHCP;
	dhcp_since = HAL_GetTick();
	ip4_addr_set_zero(ip_2_ip4(&gnetif.ip_addr));
	if (netif_is_link_up(&gnetif)) {
		dhcp_start(&gnetif);
		log_printf("net: dhcp started");
	}
}

static void start_static(enum net_mode m) {
	dhcp_stop(&gnetif);
	mode = m;
	apply_static();
	log_printf("net: static address %s", ip4addr_ntoa(netif_ip4_addr(&gnetif)));
}

void net_toggle_mode(void) {
	if (mode == NET_MODE_DHCP) {
		start_static(NET_MODE_STATIC);
	} else {
		start_dhcp();
	}
}

static void sntp_follow(void) {
	ip_addr_t server;

	log_printf("sntp: server %s", NTP_SERVER[0] ? NTP_SERVER : ip4addr_ntoa(netif_ip4_gw(&gnetif)));

	if (NTP_SERVER[0] != '\0') {
		if (!sntp_running) {
			sntp_setservername(0, NTP_SERVER);
		}
	} else {
		ip_addr_copy_from_ip4(server, *netif_ip4_gw(&gnetif));
		sntp_setserver(0, &server);
	}
	if (!sntp_running) {
		sntp_init();
		sntp_running = 1;
	} else {
		sntp_stop();
		sntp_init();
	}
}

static void status_cb(struct netif *n) {
	char ip[16], mask[16], gw[16];

	if (!netif_is_up(n) || ip4_addr_isany_val(*netif_ip4_addr(n))) {
		return;
	}
	ip4addr_ntoa_r(netif_ip4_addr(n), ip, sizeof ip);
	ip4addr_ntoa_r(netif_ip4_netmask(n), mask, sizeof mask);
	ip4addr_ntoa_r(netif_ip4_gw(n), gw, sizeof gw);
	log_printf("net: address %s mask %s gw %s", ip, mask, gw);
	if (mode == NET_MODE_DHCP && dhcp_supplied_address(n)) {
		const ip_addr_t *dns = dns_getserver(0);

		log_printf("net: dhcp bound, dns %s", dns ? ipaddr_ntoa(dns) : "none");
	}
}

static void link_cb(struct netif *n) {
	if (netif_is_link_up(n)) {
		if (mode == NET_MODE_DHCP) {
			start_dhcp();
		}
	} else {
		dhcp_stop(n);
	}
}

void net_init(void) {
	ip4_addr_t any;
	int i;

	for (i = 0; i < 6; i++) {
		snprintf(mac_text + 2 * i, 3, "%02x", eth_mac[i]);
	}
	rng ^= ((uint32_t)eth_mac[2] << 24 | (uint32_t)eth_mac[3] << 16 | (uint32_t)eth_mac[4] << 8 | eth_mac[5]);

	lwip_init();
	ip4_addr_set_zero(&any);
	netif_add(&gnetif, &any, &any, &any, NULL, ethernetif_init, ethernet_input);
	netif_set_hostname(&gnetif, NET_HOSTNAME);
	netif_set_default(&gnetif);
	netif_set_status_callback(&gnetif, status_cb);
	netif_set_link_callback(&gnetif, link_cb);
	netif_set_up(&gnetif);

	web_init();
	mqtt_app_init();
	ethernetif_check_link(&gnetif);
	dhcp_since = HAL_GetTick();
}

void net_poll(void) {
	uint32_t now = HAL_GetTick();
	int ready;

	ethernetif_input(&gnetif);
	sys_check_timeouts();
	if ((int32_t)(now - link_check_at) >= 0) {
		link_check_at = now + 500;
		ethernetif_check_link(&gnetif);
	}
	if (board_button_pressed()) {
		log_printf("net: button, switching to %s", mode == NET_MODE_DHCP ? "static" : "dhcp");
		net_toggle_mode();
	}
	if (mode == NET_MODE_DHCP && netif_is_link_up(&gnetif) && !dhcp_supplied_address(&gnetif) &&
	    now - dhcp_since >= NET_DHCP_TIMEOUT_MS) {
		log_printf("net: no dhcp answer in %u s", (unsigned)(NET_DHCP_TIMEOUT_MS / 1000));
		start_static(NET_MODE_FALLBACK);
	}
	ready = net_ready();
	if (ready && !was_ready) {
		sntp_follow();
		mqtt_app_on_address();
	} else if (!ready && was_ready) {
		mqtt_app_on_down();
	}
	was_ready = ready;
	mqtt_app_poll();
	ftp_poll();
	httpc_poll();
}

int net_resolve(const char *literal, const char *host, ip_addr_t *out, dns_found_callback done, void *arg) {
	err_t e;

	if (literal != NULL && literal[0] != '\0' && ipaddr_aton(literal, out)) {
		return 1;
	}
	if (host != NULL && host[0] != '\0') {
		e = dns_gethostbyname(host, out, done, arg);
		if (e == ERR_OK) {
			return 1;
		}
		if (e == ERR_INPROGRESS) {
			return 0;
		}
	}
	ip_addr_copy_from_ip4(*out, *netif_ip4_gw(&gnetif));
	return 1;
}
