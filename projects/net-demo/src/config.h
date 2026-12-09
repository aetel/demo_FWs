#ifndef CONFIG_H
#define CONFIG_H

/* Six comma separated bytes; make ETH_MAC_STR=02:86:00:00:00:02 overrides it */
#ifndef ETH_MAC
#define ETH_MAC 0x02, 0x86, 0x00, 0x00, 0x00, 0x01
#endif

#ifndef NET_HOSTNAME
#define NET_HOSTNAME "nucleo"
#endif

#define NET_DHCP_TIMEOUT_MS	10000u
#define NET_STATIC_IP		192, 168, 86, 50
#define NET_STATIC_MASK		255, 255, 255, 0
#define NET_STATIC_GW		192, 168, 86, 1

/* Empty: the gateway (the DHCP router) is the NTP server */
#ifndef NTP_SERVER
#define NTP_SERVER ""
#endif

/* An IPv4 literal in MQTT_BROKER_IP wins; else MQTT_BROKER_HOST is resolved; else the gateway */
#ifndef MQTT_BROKER_IP
#define MQTT_BROKER_IP ""
#endif
#ifndef MQTT_BROKER_HOST
#define MQTT_BROKER_HOST "broker.local"
#endif
#define MQTT_BROKER_PORT	1883
#define MQTT_PUBLISH_MS		5000u
#define MQTT_KEEPALIVE_S	30
#define MQTT_BACKOFF_MIN_MS	1000u
#define MQTT_BACKOFF_MAX_MS	60000u
#define MQTT_TOPIC_STATUS	"board/%s/status"
#define MQTT_TOPIC_LED_SUB	"board/%s/led/+"

#ifndef FTP_SERVER_IP
#define FTP_SERVER_IP ""
#endif
#ifndef FTP_SERVER_HOST
#define FTP_SERVER_HOST "ftp.vnet.local"
#endif
#define FTP_PORT		21
#define FTP_USER		"anonymous"
#define FTP_PASS		"nucleo@vnet.local"
#define FTP_TIMEOUT_MS		15000u
#define FTP_PREVIEW_BYTES	256

#ifndef HTTPC_URL
#define HTTPC_URL "http://example.com/"
#endif
#define HTTPC_PREVIEW_BYTES	256

#define LOG_BAUD	115200u

#endif
