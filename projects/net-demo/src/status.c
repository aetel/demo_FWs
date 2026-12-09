#include "status.h"
#include "board.h"
#include "net.h"
#include "rtc.h"
#include "lwip/ip4_addr.h"
#include <stdio.h>

int status_time(char *buf, size_t size) {
	struct wall_time t;

	if (!rtc_synced()) {
		return snprintf(buf, size, "not synchronised");
	}
	rtc_get(&t);
	return snprintf(buf, size, "%04u-%02u-%02uT%02u:%02u:%02uZ", t.year, t.month, t.day, t.hour, t.minute, t.second);
}

int status_json(char *buf, size_t size) {
	char tm[32], ip[16], gw[16];
	uint8_t led = board_led_get();
	const ip4_addr_t *a = netif_ip4_addr(&gnetif);

	status_time(tm, sizeof tm);
	ip4addr_ntoa_r(a, ip, sizeof ip);
	ip4addr_ntoa_r(netif_ip4_gw(&gnetif), gw, sizeof gw);
	return snprintf(buf, size,
		"{\"mac\":\"%s\",\"ip\":\"%s\",\"gw\":\"%s\",\"mode\":\"%s\",\"link\":%s,\"uptime_s\":%lu,"
		"\"synced\":%s,\"time\":\"%s\",\"led\":[%d,%d,%d],\"mqtt\":\"%s\"}",
		net_mac_string(), ip, gw, net_mode_name(), netif_is_link_up(&gnetif) ? "true" : "false",
		(unsigned long)net_uptime_s(), rtc_synced() ? "true" : "false", tm,
		!!(led & LED_LD1), !!(led & LED_LD2), !!(led & LED_LD3), mqtt_state_name());
}
