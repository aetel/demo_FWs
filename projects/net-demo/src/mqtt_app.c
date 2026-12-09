#include "net_app.h"
#include "stm32f4xx_hal.h"
#include "board.h"
#include "config.h"
#include "log.h"
#include "net.h"
#include "status.h"
#include "lwip/apps/mqtt.h"
#include "lwip/dns.h"
#include <stdio.h>
#include <string.h>

enum mqtt_state {
	M_IDLE,
	M_RESOLVING,
	M_CONNECTING,
	M_CONNECTED,
	M_WAITING
};

static mqtt_client_t *client;
static enum mqtt_state state;
static ip_addr_t broker;
static uint32_t retry_at, backoff = MQTT_BACKOFF_MIN_MS, publish_at;
static char topic_status[40], topic_sub[40], topic_prefix[40];
static char incoming_led;
static int incoming_ok;

const char *mqtt_state_name(void) {
	static const char *const names[] = {"idle", "resolving", "connecting", "connected", "waiting to reconnect"};

	return names[state];
}

static void schedule_retry(void) {
	state = M_WAITING;
	retry_at = HAL_GetTick() + backoff;
	log_printf("mqtt: retry in %lu ms", (unsigned long)backoff);
	backoff = backoff * 2 > MQTT_BACKOFF_MAX_MS ? MQTT_BACKOFF_MAX_MS : backoff * 2;
}

static void publish_status(void) {
	char payload[300];
	int n = status_json(payload, sizeof payload);
	err_t e;

	if (state != M_CONNECTED) {
		return;
	}
	e = mqtt_publish(client, topic_status, payload, (u16_t)n, 0, 1, NULL, NULL);
	log_printf("mqtt: publish %s (%d bytes) -> %d", topic_status, n, (int)e);
}

static void on_incoming_topic(void *arg, const char *topic, u32_t total_len) {
	size_t plen = strlen(topic_prefix), tlen = strlen(topic);

	(void)arg;
	(void)total_len;
	incoming_ok = tlen == plen + 1 && strncmp(topic, topic_prefix, plen) == 0 && topic[plen] >= '1' && topic[plen] <= '3';
	incoming_led = incoming_ok ? topic[plen] : 0;
	log_printf("mqtt: message on %s", topic);
}

static void on_incoming_data(void *arg, const u8_t *data, u16_t len, u8_t flags) {
	uint8_t bit;

	(void)arg;
	if (!incoming_ok || !(flags & MQTT_DATA_FLAG_LAST)) {
		return;
	}
	bit = (uint8_t)(1u << (incoming_led - '1'));
	if ((len == 2 && memcmp(data, "on", 2) == 0) || (len == 1 && data[0] == '1')) {
		board_led_set(board_led_get() | bit);
	} else if ((len == 3 && memcmp(data, "off", 3) == 0) || (len == 1 && data[0] == '0')) {
		board_led_set(board_led_get() & (uint8_t)~bit);
	} else if (len == 6 && memcmp(data, "toggle", 6) == 0) {
		board_led_toggle(bit);
	} else {
		log_printf("mqtt: payload ignored (%u bytes)", (unsigned)len);
		return;
	}
	log_printf("mqtt: led %c now %s", incoming_led, (board_led_get() & bit) ? "on" : "off");
	publish_status();
}

static void on_subscribed(void *arg, err_t e) {
	(void)arg;
	log_printf("mqtt: subscribe %s -> %d", topic_sub, (int)e);
}

static void on_connection(mqtt_client_t *c, void *arg, mqtt_connection_status_t status) {
	(void)arg;
	if (status == MQTT_CONNECT_ACCEPTED) {
		state = M_CONNECTED;
		backoff = MQTT_BACKOFF_MIN_MS;
		log_printf("mqtt: connected to %s", ipaddr_ntoa(&broker));
		mqtt_set_inpub_callback(c, on_incoming_topic, on_incoming_data, NULL);
		mqtt_subscribe(c, topic_sub, 1, on_subscribed, NULL);
		publish_at = HAL_GetTick();
	} else {
		log_printf("mqtt: connection ended (%d)", (int)status);
		schedule_retry();
	}
}

static void connect_now(void) {
	struct mqtt_connect_client_info_t info;
	static char client_id[32];
	err_t e;

	snprintf(client_id, sizeof client_id, "nucleo-%s", net_mac_string());
	memset(&info, 0, sizeof info);
	info.client_id = client_id;
	info.keep_alive = MQTT_KEEPALIVE_S;
	info.will_topic = topic_status;
	info.will_msg = "{\"online\":false}";
	info.will_qos = 1;
	info.will_retain = 1;
	state = M_CONNECTING;
	e = mqtt_client_connect(client, &broker, MQTT_BROKER_PORT, on_connection, NULL, &info);
	log_printf("mqtt: connecting to %s:%d -> %d", ipaddr_ntoa(&broker), MQTT_BROKER_PORT, (int)e);
	if (e != ERR_OK) {
		schedule_retry();
	}
}

static void resolved(const char *name, const ip_addr_t *addr, void *arg) {
	(void)name;
	(void)arg;
	if (state != M_RESOLVING) {
		return;
	}
	if (addr != NULL) {
		broker = *addr;
		log_printf("mqtt: %s is %s", MQTT_BROKER_HOST, ipaddr_ntoa(&broker));
	} else {
		ip_addr_copy_from_ip4(broker, *netif_ip4_gw(&gnetif));
		log_printf("mqtt: %s not found, using the gateway %s", MQTT_BROKER_HOST, ipaddr_ntoa(&broker));
	}
	connect_now();
}

static void begin(void) {
	state = M_RESOLVING;
	if (net_resolve(MQTT_BROKER_IP, MQTT_BROKER_HOST, &broker, resolved, NULL)) {
		connect_now();
	}
}

void mqtt_app_init(void) {
	snprintf(topic_status, sizeof topic_status, MQTT_TOPIC_STATUS, net_mac_string());
	snprintf(topic_sub, sizeof topic_sub, MQTT_TOPIC_LED_SUB, net_mac_string());
	snprintf(topic_prefix, sizeof topic_prefix, "board/%s/led/", net_mac_string());
	client = mqtt_client_new();
}

void mqtt_app_on_address(void) {
	backoff = MQTT_BACKOFF_MIN_MS;
	if (state == M_IDLE || state == M_WAITING) {
		begin();
	}
}

void mqtt_app_on_down(void) {
	if (state == M_CONNECTED || state == M_CONNECTING) {
		mqtt_disconnect(client);
	}
	state = M_IDLE;
}

void mqtt_app_poll(void) {
	uint32_t now = HAL_GetTick();

	if (state == M_WAITING && (int32_t)(now - retry_at) >= 0 && net_ready()) {
		begin();
	} else if (state == M_CONNECTED && (int32_t)(now - publish_at) >= 0) {
		publish_at = now + MQTT_PUBLISH_MS;
		publish_status();
	}
}
