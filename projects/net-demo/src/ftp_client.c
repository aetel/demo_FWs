#include "net_app.h"
#include "stm32f4xx_hal.h"
#include "config.h"
#include "log.h"
#include "net.h"
#include "status.h"
#include "lwip/tcp.h"
#include <stdio.h>
#include <string.h>

enum ftp_step {
	S_OFF,
	S_RESOLVE,
	S_CTRL_CONNECT,
	S_BANNER,
	S_USER,
	S_PASS,
	S_TYPE,
	S_PASV,
	S_DATA_CONNECT,
	S_XFER_START,
	S_TRANSFER,
	S_QUIT
};

static struct {
	struct tcp_pcb *ctrl, *data;
	enum ftp_step step;
	ip_addr_t server;
	char line[160];
	unsigned line_len;
	int put;
	char name[64];
	uint16_t data_port;
	int data_closed, got_226;
	uint32_t started;
} f;

static struct job_result res;

const struct job_result *ftp_result(void) {
	return &res;
}

static void fail(const char *why);

static void drop(struct tcp_pcb **pcb) {
	struct tcp_pcb *p = *pcb;

	*pcb = NULL;
	if (p == NULL) {
		return;
	}
	tcp_arg(p, NULL);
	tcp_recv(p, NULL);
	tcp_err(p, NULL);
	tcp_sent(p, NULL);
	if (tcp_close(p) != ERR_OK) {
		tcp_abort(p);
	}
}

static void cleanup(void) {
	drop(&f.ctrl);
	drop(&f.data);
	f.step = S_OFF;
}

static void fail(const char *why) {
	if (res.state != JOB_RUNNING) {
		return;
	}
	cleanup();
	res.state = JOB_ERROR;
	snprintf(res.message, sizeof res.message, "%s", why);
	log_printf("ftp: failed: %s", why);
}

static void send_cmd(const char *fmt, const char *arg) {
	char cmd[96];
	int n = snprintf(cmd, sizeof cmd, fmt, arg);

	if (f.ctrl != NULL && n > 0) {
		tcp_write(f.ctrl, cmd, (u16_t)n, TCP_WRITE_FLAG_COPY);
		tcp_output(f.ctrl);
	}
}

static void finish_if_done(void) {
	if (f.step != S_TRANSFER || !f.data_closed || !f.got_226) {
		return;
	}
	res.state = JOB_DONE;
	snprintf(res.message, sizeof res.message, f.put ? "uploaded %s" : "downloaded %s", f.name);
	log_printf("ftp: %s", res.message);
	send_cmd("QUIT\r\n%s", "");
	f.step = S_QUIT;
	drop(&f.data);
	drop(&f.ctrl);
	f.step = S_OFF;
}

static err_t data_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
	struct pbuf *q;

	(void)arg;
	(void)err;
	if (p == NULL) {
		f.data_closed = 1;
		finish_if_done();
		return ERR_OK;
	}
	for (q = p; q != NULL; q = q->next) {
		unsigned room = FTP_PREVIEW_BYTES > res.preview_len ? FTP_PREVIEW_BYTES - res.preview_len : 0;
		unsigned n = q->len < room ? q->len : room;

		memcpy(res.preview + res.preview_len, q->payload, n);
		res.preview_len += n;
		res.total += q->len;
	}
	res.preview[res.preview_len] = '\0';
	tcp_recved(pcb, p->tot_len);
	pbuf_free(p);
	return ERR_OK;
}

static void data_err(void *arg, err_t err) {
	(void)arg;
	f.data = NULL;
	if (f.step == S_TRANSFER && f.data_closed) {
		return;
	}
	if (err == ERR_RST || err == ERR_ABRT || err == ERR_CLSD) {
		f.data_closed = 1;
		finish_if_done();
		return;
	}
	fail("data connection error");
}

static void upload_log(void) {
	char body[400];
	int n = snprintf(body, sizeof body, "nucleo-net-demo status log\r\nmac %s\r\nuptime %lu s\r\n", net_mac_string(),
			 (unsigned long)net_uptime_s());

	n += status_json(body + n, sizeof body - (size_t)n);
	tcp_write(f.data, body, (u16_t)n, TCP_WRITE_FLAG_COPY);
	tcp_output(f.data);
	res.total = (unsigned long)n;
	drop(&f.data);
	f.data_closed = 1;
	finish_if_done();
}

static int parse_pasv(const char *s) {
	unsigned v[6], i;
	const char *p = strchr(s, '(');

	if (p == NULL) {
		return -1;
	}
	for (i = 0, p++; i < 6; i++) {
		v[i] = 0;
		if (*p < '0' || *p > '9') {
			return -1;
		}
		while (*p >= '0' && *p <= '9') {
			v[i] = v[i] * 10 + (unsigned)(*p++ - '0');
		}
		if (i < 5 && *p++ != ',') {
			return -1;
		}
	}
	f.data_port = (uint16_t)(v[4] * 256 + v[5]);
	return 0;
}

static err_t data_connected(void *arg, struct tcp_pcb *pcb, err_t err) {
	(void)arg;
	(void)pcb;
	if (err != ERR_OK) {
		fail("data connect failed");
		return err;
	}
	f.step = S_XFER_START;
	send_cmd(f.put ? "STOR %s\r\n" : "RETR %s\r\n", f.name);
	return ERR_OK;
}

static void on_reply(int code, const char *text) {
	log_printf("ftp: < %d %s", code, text);
	switch (f.step) {
	case S_BANNER:
		if (code == 220) {
			f.step = S_USER;
			send_cmd("USER %s\r\n", FTP_USER);
		} else {
			fail("no 220 banner");
		}
		break;
	case S_USER:
		if (code == 331) {
			f.step = S_PASS;
			send_cmd("PASS %s\r\n", FTP_PASS);
		} else if (code == 230) {
			f.step = S_TYPE;
			send_cmd("TYPE I\r\n%s", "");
		} else {
			fail("user refused");
		}
		break;
	case S_PASS:
		if (code == 230) {
			f.step = S_TYPE;
			send_cmd("TYPE I\r\n%s", "");
		} else {
			fail("login refused");
		}
		break;
	case S_TYPE:
		if (code == 200) {
			f.step = S_PASV;
			send_cmd("PASV\r\n%s", "");
		} else {
			fail("TYPE refused");
		}
		break;
	case S_PASV:
		if (code != 227 || parse_pasv(text) != 0) {
			fail("bad PASV reply");
			break;
		}
		f.step = S_DATA_CONNECT;
		f.data = tcp_new();
		if (f.data == NULL) {
			fail("out of memory");
			break;
		}
		tcp_recv(f.data, data_recv);
		tcp_err(f.data, data_err);
		if (tcp_connect(f.data, &f.server, f.data_port, data_connected) != ERR_OK) {
			fail("data connect refused");
		}
		break;
	case S_XFER_START:
		if (code == 150 || code == 125) {
			f.step = S_TRANSFER;
			if (f.put) {
				upload_log();
			}
		} else {
			snprintf(res.message, sizeof res.message, "%d %.80s", code, text);
			fail(res.message);
		}
		break;
	case S_TRANSFER:
		if (code == 226 || code == 250) {
			f.got_226 = 1;
			finish_if_done();
		} else if (code >= 400) {
			snprintf(res.message, sizeof res.message, "%d %.80s", code, text);
			fail(res.message);
		}
		break;
	default:
		break;
	}
}

static err_t ctrl_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
	struct pbuf *q;
	unsigned i;

	(void)arg;
	(void)err;
	if (p == NULL) {
		if (f.step != S_OFF && res.state == JOB_RUNNING) {
			fail("control connection closed");
		}
		return ERR_OK;
	}
	for (q = p; q != NULL && res.state == JOB_RUNNING; q = q->next) {
		for (i = 0; i < q->len && res.state == JOB_RUNNING; i++) {
			char c = ((char *)q->payload)[i];

			if (c == '\n') {
				f.line[f.line_len] = '\0';
				if (f.line_len >= 4 && f.line[3] == ' ' && f.line[0] >= '1' && f.line[0] <= '5') {
					on_reply((f.line[0] - '0') * 100 + (f.line[1] - '0') * 10 + (f.line[2] - '0'), f.line + 4);
				}
				f.line_len = 0;
			} else if (c != '\r' && f.line_len + 1 < sizeof f.line) {
				f.line[f.line_len++] = c;
			}
		}
	}
	if (f.ctrl == pcb) {
		tcp_recved(pcb, p->tot_len);
	}
	pbuf_free(p);
	return ERR_OK;
}

static void ctrl_err(void *arg, err_t err) {
	(void)arg;
	(void)err;
	f.ctrl = NULL;
	fail("control connection error");
}

static err_t ctrl_connected(void *arg, struct tcp_pcb *pcb, err_t err) {
	(void)arg;
	(void)pcb;
	if (err != ERR_OK) {
		fail("connect failed");
		return err;
	}
	f.step = S_BANNER;
	return ERR_OK;
}

static void connect_ctrl(void) {
	f.step = S_CTRL_CONNECT;
	f.ctrl = tcp_new();
	if (f.ctrl == NULL) {
		fail("out of memory");
		return;
	}
	tcp_recv(f.ctrl, ctrl_recv);
	tcp_err(f.ctrl, ctrl_err);
	if (tcp_connect(f.ctrl, &f.server, FTP_PORT, ctrl_connected) != ERR_OK) {
		fail("connect refused");
	}
}

static void resolved(const char *name, const ip_addr_t *addr, void *arg) {
	(void)name;
	(void)arg;
	if (f.step != S_RESOLVE) {
		return;
	}
	if (addr != NULL) {
		f.server = *addr;
	} else {
		ip_addr_copy_from_ip4(f.server, *netif_ip4_gw(&gnetif));
	}
	log_printf("ftp: server %s", ipaddr_ntoa(&f.server));
	connect_ctrl();
}

static int start(int put, const char *name) {
	if (res.state == JOB_RUNNING) {
		return -1;
	}
	if (!net_ready()) {
		res.state = JOB_ERROR;
		snprintf(res.message, sizeof res.message, "network is down");
		return -1;
	}
	cleanup();
	memset(&res, 0, sizeof res);
	memset(&f, 0, sizeof f);
	res.state = JOB_RUNNING;
	f.put = put;
	f.started = HAL_GetTick();
	if (put) {
		snprintf(f.name, sizeof f.name, "nucleo-%s.log", net_mac_string());
	} else {
		snprintf(f.name, sizeof f.name, "%.60s", name);
	}
	snprintf(res.message, sizeof res.message, "%s %s", put ? "uploading" : "downloading", f.name);
	log_printf("ftp: %s", res.message);
	f.step = S_RESOLVE;
	if (net_resolve(FTP_SERVER_IP, FTP_SERVER_HOST, &f.server, resolved, NULL)) {
		resolved(NULL, &f.server, NULL);
	}
	return 0;
}

int ftp_start_get(const char *name) {
	return start(0, name);
}

int ftp_start_put(void) {
	return start(1, "");
}

void ftp_poll(void) {
	if (res.state == JOB_RUNNING && HAL_GetTick() - f.started > FTP_TIMEOUT_MS) {
		fail("timeout");
	}
}
