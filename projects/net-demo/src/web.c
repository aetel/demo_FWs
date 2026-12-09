#include "net_app.h"
#include "board.h"
#include "config.h"
#include "log.h"
#include "net.h"
#include "status.h"
#include "lwip/apps/fs.h"
#include "lwip/apps/httpd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BIG_LINES	320
#define BIG_LINE_LEN	64
#define DYN_SLOTS	4
#define DYN_SIZE	640

static const char page_index[] =
	"<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"5\">"
	"<title>NUCLEO-F429ZI</title><style>body{font-family:sans-serif;margin:2em}td{padding:2px 12px}"
	"a.b{border:1px solid #444;padding:3px 10px;margin:2px;text-decoration:none}</style></head><body>"
	"<h1>NUCLEO-F429ZI</h1><table>"
	"<tr><td>IP</td><td><!--#ip--> (gateway <!--#gw-->)</td></tr>"
	"<tr><td>Mode</td><td><!--#mode--></td></tr>"
	"<tr><td>MAC</td><td><!--#mac--></td></tr>"
	"<tr><td>Uptime</td><td><!--#uptime--> s</td></tr>"
	"<tr><td>Time (SNTP)</td><td><!--#time--></td></tr>"
	"<tr><td>MQTT</td><td><!--#mqtt--></td></tr>"
	"<tr><td>LD1 green</td><td><!--#led1--> <a class=\"b\" href=\"/led.cgi?led=1&amp;state=toggle\">toggle</a></td></tr>"
	"<tr><td>LD2 blue</td><td><!--#led2--> <a class=\"b\" href=\"/led.cgi?led=2&amp;state=toggle\">toggle</a></td></tr>"
	"<tr><td>LD3 red</td><td><!--#led3--> <a class=\"b\" href=\"/led.cgi?led=3&amp;state=toggle\">toggle</a></td></tr>"
	"</table><h3>Tests</h3><ul>"
	"<li><a href=\"/api/status\">/api/status</a> (JSON)</li>"
	"<li><a href=\"/big.html\">/big.html</a> (20 KiB, TCP segmentation)</li>"
	"<li><form action=\"/api/ftp\" method=\"get\">FTP get: <input name=\"get\" value=\"hello.txt\"> "
	"<input type=\"submit\" value=\"download\"></form> <a href=\"/api/ftp?put=1\">FTP put status log</a></li>"
	"<li><form action=\"/api/http\" method=\"get\">HTTP client GET: <input name=\"url\" size=\"40\" value=\"" HTTPC_URL "\"> "
	"<input type=\"submit\" value=\"get\"></form></li>"
	"<li><form action=\"/post\" method=\"post\">POST: <input name=\"name\" value=\"padawan\"> "
	"<input name=\"msg\" value=\"hello\"> <input type=\"submit\" value=\"send\"></form></li>"
	"</ul></body></html>";

static const char page_ftp[] =
	"<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"2\">"
	"<title>FTP</title></head><body><h1>FTP</h1><p>State: <!--#ftpst--> <!--#ftpmsg--></p>"
	"<p>Bytes received: <!--#ftpsize--></p><pre><!--#ftpdata--></pre><p><a href=\"/\">back</a></p></body></html>";

static const char page_http[] =
	"<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"2\">"
	"<title>HTTP client</title></head><body><h1>HTTP client</h1><p>State: <!--#httpst--> <!--#httpmsg--></p>"
	"<p>Bytes received: <!--#httpsize--></p><pre><!--#httpdata--></pre><p><a href=\"/\">back</a></p></body></html>";

static const char page_post[] =
	"<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>POST</title></head><body><h1>POST received</h1>"
	"<p>name = <!--#pname--></p><p>msg = <!--#pmsg--></p><p>body length = <!--#plen--></p>"
	"<p><a href=\"/\">back</a></p></body></html>";

static const char *ssi_tags[] = {
	"ip", "gw", "mode", "mac", "uptime", "time", "mqtt", "led1", "led2", "led3",
	"ftpst", "ftpmsg", "ftpsize", "ftpdata", "httpst", "httpmsg", "httpsize", "httpdata",
	"pname", "pmsg", "plen"
};

enum {
	T_IP, T_GW, T_MODE, T_MAC, T_UPTIME, T_TIME, T_MQTT, T_LED1, T_LED2, T_LED3,
	T_FTPST, T_FTPMSG, T_FTPSIZE, T_FTPDATA, T_HTTPST, T_HTTPMSG, T_HTTPSIZE, T_HTTPDATA,
	T_PNAME, T_PMSG, T_PLEN
};

static struct {
	char data[DYN_SIZE];
	int used;
} dyn[DYN_SLOTS];

static struct {
	char body[257];
	unsigned len;
	unsigned total;
	char name[48];
	char msg[96];
} post;

static const char *const job_names[] = {"idle", "running", "done", "error"};

static size_t html_escape(char *out, size_t size, const char *in, size_t n) {
	size_t o = 0, i;

	for (i = 0; i < n; i++) {
		unsigned char c = (unsigned char)in[i];
		const char *rep = NULL;
		char one[2] = {(char)c, 0};

		if (c == '<') {
			rep = "&lt;";
		} else if (c == '>') {
			rep = "&gt;";
		} else if (c == '&') {
			rep = "&amp;";
		} else if (c == '\n' || c == '\r' || c == '\t' || (c >= 32 && c < 127)) {
			rep = one;
		} else {
			rep = ".";
		}
		if (o + strlen(rep) >= size) {
			break;
		}
		memcpy(out + o, rep, strlen(rep));
		o += strlen(rep);
	}
	out[o] = '\0';
	return o;
}

static u16_t ssi_handler(int index, char *out, int size) {
	const struct job_result *ftp = ftp_result();
	const struct job_result *hc = httpc_result();
	uint8_t led = board_led_get();
	char tmp[48];
	int n = 0;

	switch (index) {
	case T_IP:
		n = snprintf(out, (size_t)size, "%s", ip4addr_ntoa(netif_ip4_addr(&gnetif)));
		break;
	case T_GW:
		n = snprintf(out, (size_t)size, "%s", ip4addr_ntoa(netif_ip4_gw(&gnetif)));
		break;
	case T_MODE:
		n = snprintf(out, (size_t)size, "%s", net_mode_name());
		break;
	case T_MAC:
		n = snprintf(out, (size_t)size, "%.2s:%.2s:%.2s:%.2s:%.2s:%.2s", net_mac_string(), net_mac_string() + 2,
			     net_mac_string() + 4, net_mac_string() + 6, net_mac_string() + 8, net_mac_string() + 10);
		break;
	case T_UPTIME:
		n = snprintf(out, (size_t)size, "%lu", (unsigned long)net_uptime_s());
		break;
	case T_TIME:
		n = status_time(tmp, sizeof tmp);
		n = snprintf(out, (size_t)size, "%s", tmp);
		break;
	case T_MQTT:
		n = snprintf(out, (size_t)size, "%s", mqtt_state_name());
		break;
	case T_LED1:
	case T_LED2:
	case T_LED3:
		n = snprintf(out, (size_t)size, "%s", (led >> (index - T_LED1)) & 1 ? "on" : "off");
		break;
	case T_FTPST:
		n = snprintf(out, (size_t)size, "%s", job_names[ftp->state]);
		break;
	case T_FTPMSG:
		n = (int)html_escape(out, (size_t)size, ftp->message, strlen(ftp->message));
		break;
	case T_FTPSIZE:
		n = snprintf(out, (size_t)size, "%lu", ftp->total);
		break;
	case T_FTPDATA:
		n = (int)html_escape(out, (size_t)size, ftp->preview, ftp->preview_len);
		break;
	case T_HTTPST:
		n = snprintf(out, (size_t)size, "%s", job_names[hc->state]);
		break;
	case T_HTTPMSG:
		n = (int)html_escape(out, (size_t)size, hc->message, strlen(hc->message));
		break;
	case T_HTTPSIZE:
		n = snprintf(out, (size_t)size, "%lu", hc->total);
		break;
	case T_HTTPDATA:
		n = (int)html_escape(out, (size_t)size, hc->preview, hc->preview_len);
		break;
	case T_PNAME:
		n = (int)html_escape(out, (size_t)size, post.name, strlen(post.name));
		break;
	case T_PMSG:
		n = (int)html_escape(out, (size_t)size, post.msg, strlen(post.msg));
		break;
	case T_PLEN:
		n = snprintf(out, (size_t)size, "%u", post.total);
		break;
	default:
		break;
	}
	return (u16_t)(n < 0 ? 0 : n);
}

static const char *led_cgi(int index, int count, char *param[], char *value[]) {
	int led = 0, i;
	const char *state = "toggle";

	(void)index;
	for (i = 0; i < count; i++) {
		if (strcmp(param[i], "led") == 0) {
			led = atoi(value[i]);
		} else if (strcmp(param[i], "state") == 0) {
			state = value[i];
		}
	}
	if (led >= 1 && led <= 3) {
		uint8_t bit = (uint8_t)(1u << (led - 1));

		if (strcmp(state, "on") == 0) {
			board_led_set(board_led_get() | bit);
		} else if (strcmp(state, "off") == 0) {
			board_led_set(board_led_get() & (uint8_t)~bit);
		} else {
			board_led_toggle(bit);
		}
		log_printf("http: led %d %s", led, state);
	}
	return "/index.shtml";
}

static const char *ftp_cgi(int index, int count, char *param[], char *value[]) {
	int i;

	(void)index;
	for (i = 0; i < count; i++) {
		if (strcmp(param[i], "get") == 0 && value[i][0] != '\0') {
			log_printf("http: ftp get %s", value[i]);
			ftp_start_get(value[i]);
			break;
		}
		if (strcmp(param[i], "put") == 0) {
			log_printf("http: ftp put");
			ftp_start_put();
			break;
		}
	}
	return "/ftp.shtml";
}

static const char *httpc_cgi(int index, int count, char *param[], char *value[]) {
	const char *url = HTTPC_URL;
	int i;

	(void)index;
	for (i = 0; i < count; i++) {
		if (strcmp(param[i], "url") == 0 && value[i][0] != '\0') {
			url = value[i];
		}
	}
	log_printf("http: client get %s", url);
	httpc_start(url);
	return "/http.shtml";
}

static const tCGI cgis[] = {
	{"/led.cgi", led_cgi},
	{"/api/ftp", ftp_cgi},
	{"/api/http", httpc_cgi},
};

static int hex_value(char c) {
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return -1;
}

static void form_field(const char *body, const char *key, char *out, size_t size) {
	size_t klen = strlen(key), o = 0;
	const char *p = body;

	out[0] = '\0';
	while (p != NULL && *p != '\0') {
		if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
			for (p += klen + 1; *p != '\0' && *p != '&' && o + 1 < size; p++) {
				if (*p == '+') {
					out[o++] = ' ';
				} else if (*p == '%' && hex_value(p[1]) >= 0 && hex_value(p[2]) >= 0) {
					out[o++] = (char)(hex_value(p[1]) * 16 + hex_value(p[2]));
					p += 2;
				} else {
					out[o++] = *p;
				}
			}
			out[o] = '\0';
			return;
		}
		p = strchr(p, '&');
		if (p != NULL) {
			p++;
		}
	}
}

err_t httpd_post_begin(void *connection, const char *uri, const char *http_request, u16_t http_request_len,
		       int content_len, char *response_uri, u16_t response_uri_len, u8_t *post_auto_wnd) {
	(void)connection;
	(void)http_request;
	(void)http_request_len;
	(void)response_uri;
	(void)response_uri_len;
	*post_auto_wnd = 1;
	if (strcmp(uri, "/post") != 0 || content_len < 0) {
		return ERR_VAL;
	}
	post.len = 0;
	post.total = (unsigned)content_len;
	post.body[0] = '\0';
	return ERR_OK;
}

err_t httpd_post_receive_data(void *connection, struct pbuf *p) {
	struct pbuf *q;

	(void)connection;
	for (q = p; q != NULL; q = q->next) {
		unsigned room = (unsigned)sizeof post.body - 1 - post.len;
		unsigned n = q->len < room ? q->len : room;

		memcpy(post.body + post.len, q->payload, n);
		post.len += n;
	}
	post.body[post.len] = '\0';
	pbuf_free(p);
	return ERR_OK;
}

void httpd_post_finished(void *connection, char *response_uri, u16_t response_uri_len) {
	(void)connection;
	form_field(post.body, "name", post.name, sizeof post.name);
	form_field(post.body, "msg", post.msg, sizeof post.msg);
	log_printf("http: post name=%s msg=%s (%u bytes)", post.name, post.msg, post.total);
	snprintf(response_uri, response_uri_len, "/post.shtml");
}

static void big_line(unsigned n, char *out) {
	static const char pat[] = "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
	unsigned i;

	if (n == 0) {
		memset(out, ' ', BIG_LINE_LEN);
		memcpy(out, "<html><body><pre>", 17);
	} else if (n == BIG_LINES - 1) {
		memset(out, ' ', BIG_LINE_LEN);
		memcpy(out, "</pre></body></html>", 20);
	} else {
		snprintf(out, 8, "L%04u ", n % 10000u);
		for (i = 6; i < BIG_LINE_LEN - 1; i++) {
			out[i] = pat[(n + i) % (sizeof pat - 1)];
		}
	}
	out[BIG_LINE_LEN - 1] = '\n';
}

int fs_open_custom(struct fs_file *file, const char *name) {
	int i, n;

	memset(file, 0, sizeof *file);
	if (strcmp(name, "/index.shtml") == 0) {
		file->data = page_index;
		file->len = (int)sizeof page_index - 1;
	} else if (strcmp(name, "/ftp.shtml") == 0) {
		file->data = page_ftp;
		file->len = (int)sizeof page_ftp - 1;
	} else if (strcmp(name, "/http.shtml") == 0) {
		file->data = page_http;
		file->len = (int)sizeof page_http - 1;
	} else if (strcmp(name, "/post.shtml") == 0) {
		file->data = page_post;
		file->len = (int)sizeof page_post - 1;
	} else if (strcmp(name, "/big.html") == 0) {
		file->len = BIG_LINES * BIG_LINE_LEN;
		return 1;
	} else if (strcmp(name, "/api/status") == 0) {
		for (i = 0; i < DYN_SLOTS && dyn[i].used; i++) {
		}
		if (i == DYN_SLOTS) {
			return 0;
		}
		n = snprintf(dyn[i].data, DYN_SIZE, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n"
			     "Connection: close\r\n\r\n");
		n += status_json(dyn[i].data + n, DYN_SIZE - (size_t)n);
		dyn[i].used = 1;
		file->data = dyn[i].data;
		file->len = n;
		file->index = n;
		file->flags = FS_FILE_FLAGS_HEADER_INCLUDED;
		return 1;
	} else {
		return 0;
	}
	file->index = file->len;
	file->flags = FS_FILE_FLAGS_SSI;
	return 1;
}

void fs_close_custom(struct fs_file *file) {
	int i;

	for (i = 0; i < DYN_SLOTS; i++) {
		if (file->data == dyn[i].data) {
			dyn[i].used = 0;
		}
	}
}

int fs_read_custom(struct fs_file *file, char *buffer, int count) {
	char line[BIG_LINE_LEN];
	int done = 0;

	if (file->index >= file->len) {
		return FS_READ_EOF;
	}
	while (done < count && file->index < file->len) {
		unsigned off = (unsigned)file->index % BIG_LINE_LEN;
		int n = (int)(BIG_LINE_LEN - off);

		if (n > count - done) {
			n = count - done;
		}
		big_line((unsigned)file->index / BIG_LINE_LEN, line);
		memcpy(buffer + done, line + off, (size_t)n);
		done += n;
		file->index += n;
	}
	return done;
}

void web_init(void) {
	httpd_init();
	http_set_cgi_handlers(cgis, (int)(sizeof cgis / sizeof cgis[0]));
	http_set_ssi_handler(ssi_handler, ssi_tags, (int)(sizeof ssi_tags / sizeof ssi_tags[0]));
	log_printf("http: server on port 80");
}
