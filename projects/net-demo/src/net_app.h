#ifndef NET_APP_H
#define NET_APP_H

#include "lwip/dns.h"
#include "lwip/ip_addr.h"

void web_init(void);
void mqtt_app_init(void);
void mqtt_app_poll(void);
void mqtt_app_on_address(void);
void mqtt_app_on_down(void);

enum job_state {
	JOB_IDLE,
	JOB_RUNNING,
	JOB_DONE,
	JOB_ERROR
};

struct job_result {
	enum job_state state;
	char message[96];
	char preview[256 + 1];
	unsigned preview_len;
	unsigned long total;
};

int ftp_start_get(const char *name);
int ftp_start_put(void);
void ftp_poll(void);
const struct job_result *ftp_result(void);

int httpc_start(const char *url);
void httpc_poll(void);
const struct job_result *httpc_result(void);

int net_resolve(const char *literal, const char *host, ip_addr_t *out, dns_found_callback done, void *arg);

#endif
