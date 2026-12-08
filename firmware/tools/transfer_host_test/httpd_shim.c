// Servidor de imitação: só para os testes no computador (run.sh).
// Servidor HTTP/1.1 simples (uma conexão por vez, keep-alive) com a API do esp_http_server.
#include <arpa/inet.h>
#include <ctype.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>
#include "esp_http_server.h"
typedef struct { int fd; char hdrs[4096]; char status[64]; char type[64]; char extra[512]; bool chunked; bool sent; size_t body_left; char pre[8192]; size_t pre_len, pre_pos; } conn_t;
static httpd_uri_t s_uris[8]; static int s_nuris; static int s_listen = -1; static httpd_uri_match_func_t s_match;
bool httpd_uri_match_wildcard(const char *t, const char *u, size_t len) { size_t tl = strlen(t); if (tl && t[tl-1] == '*') return len >= tl - 1 && strncmp(t, u, tl - 1) == 0; return len == tl && strncmp(t, u, len) == 0; }
static int method_of(const char *m) { if (!strcmp(m,"GET")) return HTTP_GET; if (!strcmp(m,"POST")) return HTTP_POST; if (!strcmp(m,"PUT")) return HTTP_PUT; if (!strcmp(m,"PATCH")) return HTTP_PATCH; if (!strcmp(m,"DELETE")) return HTTP_DELETE; if (!strcmp(m,"HEAD")) return HTTP_HEAD; return -1; }
static int raw_recv(conn_t *c, char *buf, size_t len) { if (c->pre_pos < c->pre_len) { size_t n = c->pre_len - c->pre_pos; if (n > len) n = len; memcpy(buf, c->pre + c->pre_pos, n); c->pre_pos += n; return (int)n; } return (int)recv(c->fd, buf, len, 0); }
int httpd_req_recv(httpd_req_t *r, char *buf, size_t len) { conn_t *c = r->aux; if (c->body_left == 0) return 0; if (len > c->body_left) len = c->body_left; int n = raw_recv(c, buf, len); if (n > 0) c->body_left -= n; return n <= 0 ? -1 : n; }
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *r, const char *field, char *val, size_t size) { conn_t *c = r->aux; size_t fl = strlen(field); for (char *l = c->hdrs; *l; ) { char *e = strstr(l, "\r\n"); if (!e) break; if ((size_t)(e - l) > fl && !strncasecmp(l, field, fl) && l[fl] == ':') { char *v = l + fl + 1; while (*v == ' ') v++; size_t n = e - v; if (n >= size) n = size - 1; memcpy(val, v, n); val[n] = 0; return ESP_OK; } l = e + 2; } return ESP_ERR_NOT_FOUND; }
esp_err_t httpd_req_get_url_query_str(httpd_req_t *r, char *buf, size_t len) { char *q = strchr(r->uri, '?'); if (!q) return ESP_ERR_NOT_FOUND; snprintf(buf, len, "%s", q + 1); return ESP_OK; }
esp_err_t httpd_query_key_value(const char *q, const char *key, char *val, size_t size) { size_t kl = strlen(key); for (const char *p = q; p && *p; ) { if (!strncmp(p, key, kl) && p[kl] == '=') { const char *v = p + kl + 1; size_t n = strcspn(v, "&"); if (n >= size) n = size - 1; memcpy(val, v, n); val[n] = 0; return ESP_OK; } p = strchr(p, '&'); if (p) p++; } return ESP_ERR_NOT_FOUND; }
esp_err_t httpd_resp_set_status(httpd_req_t *r, const char *s) { snprintf(((conn_t *)r->aux)->status, 64, "%s", s); return ESP_OK; }
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *t) { snprintf(((conn_t *)r->aux)->type, 64, "%s", t); return ESP_OK; }
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *f, const char *v) { conn_t *c = r->aux; size_t l = strlen(c->extra); snprintf(c->extra + l, sizeof c->extra - l, "%s: %s\r\n", f, v); return ESP_OK; }
static void send_all(int fd, const char *b, size_t n) { while (n) { ssize_t k = send(fd, b, n, MSG_NOSIGNAL); if (k <= 0) return; b += k; n -= k; } }
static void send_head(conn_t *c, const char *len_hdr) { char h[1024]; int n = snprintf(h, sizeof h, "HTTP/1.1 %s\r\nContent-Type: %s\r\n%s%s\r\n", c->status, c->type, c->extra, len_hdr); send_all(c->fd, h, n); c->sent = true; }
esp_err_t httpd_resp_send(httpd_req_t *r, const char *buf, ssize_t len) { conn_t *c = r->aux; if (len < 0) len = buf ? strlen(buf) : 0; char cl[64]; snprintf(cl, sizeof cl, "Content-Length: %zd\r\n", len); send_head(c, cl); if (len && r->method != HTTP_HEAD) send_all(c->fd, buf, len); return ESP_OK; }
esp_err_t httpd_resp_send_chunk(httpd_req_t *r, const char *buf, ssize_t len) { conn_t *c = r->aux; if (!c->sent) { send_head(c, "Transfer-Encoding: chunked\r\n"); c->chunked = true; } if (len < 0) len = buf ? strlen(buf) : 0; char h[32]; int n = snprintf(h, sizeof h, "%zx\r\n", len); send_all(c->fd, h, n); if (len) send_all(c->fd, buf, len); send_all(c->fd, "\r\n", 2); return ESP_OK; }
int httpd_req_to_sockfd(httpd_req_t *r) { return ((conn_t *)r->aux)->fd; }
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u) { s_uris[s_nuris++] = *u; return ESP_OK; }
static void serve(int fd) {
    conn_t *c = calloc(1, sizeof *c); c->fd = fd;
    for (;;) {
        // lê cabeçalhos
        size_t n = 0; char *end = NULL;
        memmove(c->pre, c->pre + c->pre_pos, c->pre_len - c->pre_pos); c->pre_len -= c->pre_pos; c->pre_pos = 0; n = c->pre_len;
        while (!(end = (c->pre_len ? memmem(c->pre, c->pre_len, "\r\n\r\n", 4) : NULL))) { ssize_t k = recv(fd, c->pre + c->pre_len, sizeof c->pre - c->pre_len, 0); if (k <= 0) goto out; c->pre_len += k; }
        (void)n; size_t hl = end - c->pre + 4; char line[CONFIG_HTTPD_MAX_URI_LEN + 64]; char *eol = strstr(c->pre, "\r\n"); size_t ll = eol - c->pre; if (ll >= sizeof line) goto out; memcpy(line, c->pre, ll); line[ll] = 0;
        size_t rest = hl - ll - 2; if (rest >= sizeof c->hdrs) goto out; memcpy(c->hdrs, eol + 2, rest); c->hdrs[rest] = 0; c->pre_pos = hl;
        char m[16], uri[CONFIG_HTTPD_MAX_URI_LEN + 1]; if (sscanf(line, "%15s %512s", m, uri) != 2) goto out;
        httpd_req_t r = {0}; r.aux = c; r.method = method_of(m); snprintf(r.uri, sizeof r.uri, "%s", uri);
        char cl[32] = "0"; httpd_req_get_hdr_value_str(&r, "Content-Length", cl, sizeof cl); r.content_len = strtoul(cl, NULL, 10); c->body_left = r.content_len;
        strcpy(c->status, "200 OK"); strcpy(c->type, "text/html"); c->extra[0] = 0; c->chunked = c->sent = false;
        size_t plen = strcspn(r.uri, "?"); httpd_uri_t *h = NULL; for (int i = 0; i < s_nuris; i++) if ((int)s_uris[i].method == r.method && s_match(s_uris[i].uri, r.uri, plen)) { h = &s_uris[i]; break; }
        esp_err_t err = h ? h->handler(&r) : (httpd_resp_set_status(&r, "404 Not Found"), httpd_resp_send(&r, "", 0));
        if (err != ESP_OK) goto out;  // como o ESP-IDF: erro fecha a conexão
        if (!c->sent) { httpd_resp_send(&r, "", 0); }
        while (c->body_left) { char tmp[4096]; if (httpd_req_recv(&r, tmp, sizeof tmp) <= 0) goto out; }  // descarta o resto do corpo
    }
out: close(fd); free(c);
}
static void *loop(void *arg) { for (;;) { int fd = accept(s_listen, NULL, NULL); if (fd < 0) break; serve(fd); } return NULL; }
esp_err_t httpd_start(httpd_handle_t *h, const httpd_config_t *cfg) { s_match = cfg->uri_match_fn; s_listen = socket(AF_INET, SOCK_STREAM, 0); int one = 1; setsockopt(s_listen, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(cfg->server_port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)}; if (bind(s_listen, (void *)&a, sizeof a) || listen(s_listen, 4)) return ESP_FAIL; pthread_t t; pthread_create(&t, NULL, loop, NULL); *h = (void *)1; return ESP_OK; }
esp_err_t httpd_stop(httpd_handle_t h) { shutdown(s_listen, SHUT_RDWR); close(s_listen); return ESP_OK; }
