#include "net_app.h"
#include "stm32f4xx_hal.h"
#include "config.h"
#include "log.h"
#include "net.h"
#include "lwip/apps/http_client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HTTPC_TIMEOUT_MS 20000u

static struct job_result res;
static uint32_t started;
static uintptr_t generation;
static char host[64], path[128];
/* lwIP keeps the pointer to the settings for the life of the request */
static httpc_connection_t settings;

const struct job_result *httpc_result(void) {
	return &res;
}

static err_t on_headers(httpc_state_t *conn, void *arg, struct pbuf *hdr, u16_t hdr_len, u32_t content_len) {
	(void)conn;
	(void)hdr;
	if ((uintptr_t)arg == generation) {
		log_printf("httpc: headers %u bytes, content-length %lu", (unsigned)hdr_len, (unsigned long)content_len);
	}
	return ERR_OK;
}

static err_t on_body(void *arg, struct altcp_pcb *conn, struct pbuf *p, err_t err) {
	struct pbuf *q;

	if (p == NULL) {
		return ERR_OK;
	}
	if ((uintptr_t)arg == generation && err == ERR_OK) {
		for (q = p; q != NULL; q = q->next) {
			unsigned room = HTTPC_PREVIEW_BYTES > res.preview_len ? HTTPC_PREVIEW_BYTES - res.preview_len : 0;
			unsigned n = q->len < room ? q->len : room;

			memcpy(res.preview + res.preview_len, q->payload, n);
			res.preview_len += n;
		}
		res.preview[res.preview_len] = '\0';
		res.total += p->tot_len;
	}
	altcp_recved(conn, p->tot_len);
	pbuf_free(p);
	return ERR_OK;
}

static void on_result(void *arg, httpc_result_t result, u32_t len, u32_t status, err_t err) {
	if ((uintptr_t)arg != generation || res.state != JOB_RUNNING) {
		return;
	}
	if (result == HTTPC_RESULT_OK) {
		res.state = JOB_DONE;
		snprintf(res.message, sizeof res.message, "HTTP %lu, %lu bytes", (unsigned long)status, (unsigned long)len);
	} else {
		res.state = JOB_ERROR;
		snprintf(res.message, sizeof res.message, "failed (result %d, err %d)", (int)result, (int)err);
	}
	log_printf("httpc: %s", res.message);
}

static int split_url(const char *url) {
	const char *p = url, *slash;
	size_t n;

	if (strncmp(p, "http://", 7) == 0) {
		p += 7;
	}
	slash = strchr(p, '/');
	n = slash ? (size_t)(slash - p) : strlen(p);
	if (n == 0 || n >= sizeof host) {
		return -1;
	}
	memcpy(host, p, n);
	host[n] = '\0';
	snprintf(path, sizeof path, "%s", slash ? slash : "/");
	return 0;
}

int httpc_start(const char *url) {
	char *colon;
	unsigned port = 80;
	err_t e;

	if (res.state == JOB_RUNNING) {
		return -1;
	}
	memset(&res, 0, sizeof res);
	if (!net_ready() || split_url(url) != 0) {
		res.state = JOB_ERROR;
		snprintf(res.message, sizeof res.message, net_ready() ? "bad url" : "network is down");
		return -1;
	}
	colon = strchr(host, ':');
	if (colon != NULL) {
		*colon = '\0';
		port = (unsigned)atoi(colon + 1);
	}
	memset(&settings, 0, sizeof settings);
	settings.headers_done_fn = on_headers;
	settings.result_fn = on_result;
	generation++;
	res.state = JOB_RUNNING;
	started = HAL_GetTick();
	snprintf(res.message, sizeof res.message, "GET http://%.40s:%u%.30s", host, port, path);
	log_printf("httpc: %s", res.message);
	e = httpc_get_file_dns(host, (u16_t)port, path, &settings, on_body, (void *)generation, NULL);
	if (e != ERR_OK) {
		res.state = JOB_ERROR;
		snprintf(res.message, sizeof res.message, "could not start (%d)", (int)e);
		return -1;
	}
	return 0;
}

void httpc_poll(void) {
	if (res.state == JOB_RUNNING && HAL_GetTick() - started > HTTPC_TIMEOUT_MS) {
		generation++;
		res.state = JOB_ERROR;
		snprintf(res.message, sizeof res.message, "timeout");
		log_printf("httpc: timeout");
	}
}
