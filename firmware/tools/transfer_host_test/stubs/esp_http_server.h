// Imitação mínima do esp_http_server para testar o api.c no computador.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
#include "esp_err.h"
#define CONFIG_HTTPD_MAX_URI_LEN 512
#define HTTPD_RESP_USE_STRLEN -1
#define HTTPD_SOCK_ERR_TIMEOUT -3
typedef enum { HTTP_DELETE = 0, HTTP_GET = 1, HTTP_HEAD = 2, HTTP_POST = 3, HTTP_PUT = 4, HTTP_PATCH = 28 } httpd_method_t;
typedef void *httpd_handle_t;
typedef struct httpd_req { httpd_handle_t handle; int method; char uri[CONFIG_HTTPD_MAX_URI_LEN + 1]; size_t content_len; void *aux; } httpd_req_t;
typedef struct { const char *uri; httpd_method_t method; esp_err_t (*handler)(httpd_req_t *r); void *user_ctx; } httpd_uri_t;
typedef bool (*httpd_uri_match_func_t)(const char *, const char *, size_t);
typedef struct { unsigned task_priority; size_t stack_size; int core_id; unsigned server_port; int max_open_sockets; int max_uri_handlers; bool lru_purge_enable; int recv_wait_timeout; int send_wait_timeout; httpd_uri_match_func_t uri_match_fn; } httpd_config_t;
#define HTTPD_DEFAULT_CONFIG() { .task_priority = 5, .stack_size = 4096, .server_port = 80, .max_open_sockets = 7, .max_uri_handlers = 8 }
esp_err_t httpd_start(httpd_handle_t *h, const httpd_config_t *c);
esp_err_t httpd_stop(httpd_handle_t h);
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u);
bool httpd_uri_match_wildcard(const char *t, const char *u, size_t len);
int httpd_req_recv(httpd_req_t *r, char *buf, size_t len);
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *r, const char *field, char *val, size_t size);
esp_err_t httpd_req_get_url_query_str(httpd_req_t *r, char *buf, size_t len);
esp_err_t httpd_query_key_value(const char *q, const char *key, char *val, size_t size);
esp_err_t httpd_resp_set_status(httpd_req_t *r, const char *s);
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *t);
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *f, const char *v);
esp_err_t httpd_resp_send(httpd_req_t *r, const char *buf, ssize_t len);
esp_err_t httpd_resp_send_chunk(httpd_req_t *r, const char *buf, ssize_t len);
int httpd_req_to_sockfd(httpd_req_t *r);
