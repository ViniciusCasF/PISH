// API local do modo de download (Parte 4).
// Contrato: docs/10-interfaces-e-protocolos.md §5, com as regras do
// protótipo no §5.8. O dispositivo simulado (tools/device-sim) implementa o
// mesmo contrato e serve de referência.
//
// O servidor HTTP do ESP-IDF atende um pedido por vez, numa tarefa própria.
// Por isso os buffers abaixo são estáticos e a biblioteca (library.c) não
// precisa de trava.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_http_server.h"
#include "esp_log.h"

#ifdef ESP_PLATFORM
#include "lwip/sockets.h"
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include "library.h"
#include "session.h"
#include "tjson.h"
#include "transfer_priv.h"

static const char *TAG = "api";

#define PREFIX          "/api/v1"
#define BODY_MAX        2048          // corpo JSON dos pedidos
#define OUT_MAX         2048          // resposta JSON (ou um item da lista)
#define CHUNK_BUF       (8 * 1024)    // pedaço lido da rede e gravado no cartão
#define DEFAULT_CHUNK   (256 * 1024)  // bloco sugerido ao app
#define MAX_CHUNK       (1024 * 1024)
#define PAGE_MAX        200

static httpd_handle_t s_server;
static char s_body[BODY_MAX + 1];
static char s_out[OUT_MAX];
static uint8_t *s_chunk;

// ---------------------------------------------------------------------------
// Respostas
// ---------------------------------------------------------------------------

static const char *status_text(int code)
{
    switch (code) {
    case 200: return "200 OK";
    case 201: return "201 Created";
    case 204: return "204 No Content";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 404: return "404 Not Found";
    case 409: return "409 Conflict";
    case 413: return "413 Payload Too Large";
    case 415: return "415 Unsupported Media Type";
    case 422: return "422 Unprocessable Entity";
    case 423: return "423 Locked";
    case 429: return "429 Too Many Requests";
    case 501: return "501 Not Implemented";
    case 503: return "503 Service Unavailable";
    case 507: return "507 Insufficient Storage";
    default: return "500 Internal Server Error";
    }
}

static esp_err_t send_json(httpd_req_t *req, int code, const char *body)
{
    httpd_resp_set_status(req, status_text(code));
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t send_empty(httpd_req_t *req, int code)
{
    httpd_resp_set_status(req, status_text(code));
    return httpd_resp_send(req, NULL, 0);
}

static esp_err_t send_error(httpd_req_t *req, int code, const char *err_code, const char *message)
{
    char buf[256];
    jbuf_t jb;
    jb_init(&jb, buf, sizeof(buf));
    bool first = true;
    jb_raw(&jb, "{");
    jb_key(&jb, &first, "code");
    jb_str(&jb, err_code);
    jb_key(&jb, &first, "message");
    jb_str(&jb, message);
    jb_raw(&jb, "}");
    return send_json(req, code, buf);
}

static void item_json(jbuf_t *jb, const lib_item_t *it)
{
    bool first = true;
    jb_raw(jb, "{");
    jb_key(jb, &first, "item_id");
    jb_str(jb, it->item_id);
    jb_key(jb, &first, "path");
    jb_str(jb, it->path);
    jb_key(jb, &first, "playlist");
    jb_str(jb, it->playlist);
    jb_key(jb, &first, "title");
    jb_str(jb, it->title);
    jb_key(jb, &first, "artist");
    jb_str(jb, it->artist);
    jb_key(jb, &first, "size_bytes");
    jb_printf(jb, "%llu", (unsigned long long)it->size_bytes);
    jb_key(jb, &first, "sha256");
    jb_str(jb, it->sha256[0] ? it->sha256 : NULL);
    jb_key(jb, &first, "origin");
    jb_str(jb, it->from_app ? "app" : "card");
    jb_key(jb, &first, "pinned");
    jb_raw(jb, it->pinned ? "true" : "false");
    jb_key(jb, &first, "duration_ms");
    if (it->duration_ms >= 0) {
        jb_printf(jb, "%lld", (long long)it->duration_ms);
    } else {
        jb_raw(jb, "null");
    }
    jb_key(jb, &first, "source_id");
    jb_str(jb, it->source_id[0] ? it->source_id : NULL);
    jb_raw(jb, "}");
}

// ---------------------------------------------------------------------------
// Pedido
// ---------------------------------------------------------------------------

// Caminho sem a query, em "out".
static void req_path(httpd_req_t *req, char *out, size_t size)
{
    size_t len = strcspn(req->uri, "?");
    if (len >= size) {
        len = size - 1;
    }
    memcpy(out, req->uri, len);
    out[len] = '\0';
}

// IPv4 de quem fez o pedido (0 se não der para saber).
static uint32_t client_ip(httpd_req_t *req)
{
    int fd = httpd_req_to_sockfd(req);
    struct sockaddr_storage addr;
    socklen_t len = sizeof(addr);
    if (getpeername(fd, (struct sockaddr *)&addr, &len) != 0) {
        return 0;
    }
    if (addr.ss_family == AF_INET) {
        return ((struct sockaddr_in *)&addr)->sin_addr.s_addr;
    }
    if (addr.ss_family == AF_INET6) {
        // IPv4 mapeado em IPv6: os 4 últimos bytes.
        const uint8_t *b = (const uint8_t *)&((struct sockaddr_in6 *)&addr)->sin6_addr;
        uint32_t v;
        memcpy(&v, b + 12, 4);
        return v;
    }
    return 0;
}

static bool authorized(httpd_req_t *req)
{
    char auth[96] = "";
    if (httpd_req_get_hdr_value_str(req, "Authorization", auth, sizeof(auth)) != ESP_OK) {
        return false;
    }
    if (!session_check(auth, client_ip(req), transfer_now_ms())) {
        return false;
    }
    transfer_note_activity();
    return true;
}

// Lê o corpo JSON em s_body. Devolve false (e já responde) se não der.
static bool read_body(httpd_req_t *req)
{
    if (req->content_len > BODY_MAX) {
        send_error(req, 413, "too_large", "Corpo grande demais");
        return false;
    }
    size_t got = 0;
    while (got < req->content_len) {
        int n = httpd_req_recv(req, s_body + got, req->content_len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (n <= 0) {
            return false;  // conexão caiu: não há a quem responder
        }
        got += (size_t)n;
    }
    s_body[got] = '\0';
    return true;
}

static bool query_value(httpd_req_t *req, const char *key, char *out, size_t size)
{
    char query[128];
    return httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
           httpd_query_key_value(query, key, out, size) == ESP_OK;
}

// "%C3%A7" vira "ç"; "+" fica como está (é caminho, não formulário).
static void url_decode(const char *in, char *out, size_t size)
{
    size_t n = 0;
    while (*in != '\0' && n + 1 < size) {
        if (in[0] == '%' && in[1] != '\0' && in[2] != '\0') {
            char hex[3] = {in[1], in[2], '\0'};
            char *end;
            long v = strtol(hex, &end, 16);
            if (*end == '\0') {
                out[n++] = (char)v;
                in += 3;
                continue;
            }
        }
        out[n++] = *in++;
    }
    out[n] = '\0';
}

// Copia o ID depois de "prefix" (até a próxima "/"). false se inválido.
static bool path_id(const char *path, const char *prefix, char *out, size_t size, const char **rest)
{
    size_t plen = strlen(prefix);
    if (strncmp(path, prefix, plen) != 0) {
        return false;
    }
    const char *id = path + plen;
    size_t len = strcspn(id, "/");
    if (len == 0 || len >= size) {
        return false;
    }
    memcpy(out, id, len);
    out[len] = '\0';
    if (rest) {
        *rest = id + len;
    }
    return lib_valid_id(out);
}

// ---------------------------------------------------------------------------
// Sessão (§5.3)
// ---------------------------------------------------------------------------

static esp_err_t get_info(httpd_req_t *req)
{
    jbuf_t jb;
    jb_init(&jb, s_out, sizeof(s_out));
    bool first = true;
    jb_raw(&jb, "{");
    jb_key(&jb, &first, "model");
    jb_str(&jb, "SoundWatch");
    jb_key(&jb, &first, "device_id");
    jb_str(&jb, transfer_device_id());
    jb_key(&jb, &first, "api");
    jb_raw(&jb, "1");
    jb_key(&jb, &first, "tls");
    jb_raw(&jb, "false");
    jb_key(&jb, &first, "firmware");
    jb_str(&jb, transfer_firmware_version());
    jb_key(&jb, &first, "pairing");
    jb_str(&jb, "code");
    jb_raw(&jb, "}");
    return send_json(req, 200, s_out);
}

static esp_err_t post_challenge(httpd_req_t *req)
{
    char nonce[SESSION_NONCE_LEN + 1];
    session_challenge(transfer_now_ms(), nonce);
    snprintf(s_out, sizeof(s_out), "{\"device_nonce\":\"%s\",\"expires_in\":%d}", nonce, SESSION_CHALLENGE_S);
    return send_json(req, 200, s_out);
}

static esp_err_t post_session(httpd_req_t *req)
{
    if (!read_body(req)) {
        return ESP_FAIL;
    }
    char client_id[48], client_nonce[72], device_nonce[40], proof[72], client_time[40];
    if (!tjson_get_string(s_body, "client_id", client_id, sizeof(client_id)) ||
        !tjson_get_string(s_body, "client_nonce", client_nonce, sizeof(client_nonce)) ||
        !tjson_get_string(s_body, "device_nonce", device_nonce, sizeof(device_nonce)) ||
        !tjson_get_string(s_body, "proof", proof, sizeof(proof))) {
        return send_error(req, 400, "bad_request", "Corpo inválido");
    }
    session_open_req_t r = {
        .client_id = client_id, .client_nonce = client_nonce, .device_nonce = device_nonce, .proof = proof};
    char token[SESSION_TOKEN_LEN + 1], device_proof[SESSION_PROOF_LEN + 1];
    uint32_t retry = 0;
    int code = session_open(&r, client_ip(req), transfer_now_ms(), token, device_proof, &retry);
    switch (code) {
    case 200:
        break;
    case 429: {
        char ra[12];
        snprintf(ra, sizeof(ra), "%lu", (unsigned long)retry);
        httpd_resp_set_hdr(req, "Retry-After", ra);
        return send_error(req, 429, "rate_limited", "Muitas tentativas; espere");
    }
    case 423:
        return send_error(req, 423, "locked", "Já existe outra sessão ativa");
    default:
        return send_error(req, 401, "unauthorized", "Prova ou desafio inválido: confira o código de pareamento");
    }
    if (tjson_get_string(s_body, "client_time", client_time, sizeof(client_time))) {
        transfer_set_clock(client_time);
    }
    transfer_note_activity();
    ESP_LOGI(TAG, "Sessão aberta por %s.", client_id);
    snprintf(s_out, sizeof(s_out), "{\"token\":\"%s\",\"expires_in\":%d,\"device_proof\":\"%s\"}", token,
             SESSION_IDLE_S, device_proof);
    return send_json(req, 200, s_out);
}

static esp_err_t delete_session(httpd_req_t *req)
{
    char stop[8] = "";
    query_value(req, "stop_mode", stop, sizeof(stop));
    session_close();
    if (strcmp(stop, "true") == 0 || strcmp(stop, "1") == 0) {
        transfer_request_stop();
    }
    return send_empty(req, 204);
}

// ---------------------------------------------------------------------------
// Estado, itens e playlists (§5.4 e §5.8)
// ---------------------------------------------------------------------------

typedef struct {
    jbuf_t *jb;
    bool first;
} list_ctx_t;

static void state_upload_cb(const lib_upload_t *up, void *ctx)
{
    list_ctx_t *c = ctx;
    jb_raw(c->jb, c->first ? "{" : ",{");
    c->first = false;
    bool f = true;
    jb_key(c->jb, &f, "upload_id");
    jb_str(c->jb, up->upload_id);
    jb_key(c->jb, &f, "item_id");
    jb_str(c->jb, up->item_id);
    jb_key(c->jb, &f, "offset");
    jb_printf(c->jb, "%llu", (unsigned long long)up->offset);
    jb_key(c->jb, &f, "size_bytes");
    jb_printf(c->jb, "%llu", (unsigned long long)up->size_bytes);
    jb_raw(c->jb, "}");
}

static void free_space(uint64_t *total, uint64_t *free_bytes)
{
    transfer_space(total, free_bytes);
    uint64_t reserved = lib_reserved_bytes();
    *free_bytes = *free_bytes > reserved ? *free_bytes - reserved : 0;
}

static esp_err_t get_state(httpd_req_t *req)
{
    uint64_t total, free_bytes;
    free_space(&total, &free_bytes);
    jbuf_t jb;
    jb_init(&jb, s_out, sizeof(s_out));
    jb_printf(&jb, "{\"api\":1,\"firmware\":");
    jb_str(&jb, transfer_firmware_version());
    jb_printf(&jb, ",\"applied_version\":%lld", (long long)lib_applied_version());
    jb_printf(&jb, ",\"items_count\":%u,\"playlists_count\":%u", (unsigned)lib_count(),
              (unsigned)lib_playlist_count());
    jb_printf(&jb, ",\"storage\":{\"total_bytes\":%llu", (unsigned long long)total);
    jb_printf(&jb, ",\"used_bytes\":%llu", (unsigned long long)(total - free_bytes));
    jb_printf(&jb, ",\"free_bytes\":%llu}", (unsigned long long)free_bytes);
    jb_raw(&jb, ",\"battery\":null,\"charging\":null,\"local_changes\":[],\"uploads\":[");
    list_ctx_t c = {.jb = &jb, .first = true};
    lib_list_uploads(state_upload_cb, &c);
    jb_raw(&jb, "]}");
    if (jb.overflow) {
        return send_error(req, 500, "internal", "Resposta grande demais");
    }
    return send_json(req, 200, s_out);
}

typedef struct {
    httpd_req_t *req;
    bool first;
    bool failed;
} stream_ctx_t;

static void stream_item_cb(const lib_item_t *it, void *ctx)
{
    stream_ctx_t *c = ctx;
    jbuf_t jb;
    jb_init(&jb, s_out, sizeof(s_out));
    if (!c->first) {
        jb_raw(&jb, ",");
    }
    item_json(&jb, it);
    c->first = false;
    if (!c->failed && httpd_resp_send_chunk(c->req, s_out, (ssize_t)jb.len) != ESP_OK) {
        c->failed = true;
    }
}

static esp_err_t get_items(httpd_req_t *req)
{
    char cursor[16] = "0", limit_s[16] = "50";
    query_value(req, "cursor", cursor, sizeof(cursor));
    query_value(req, "limit", limit_s, sizeof(limit_s));
    long start = strtol(cursor[0] ? cursor : "0", NULL, 10);
    long limit = strtol(limit_s, NULL, 10);
    if (start < 0) {
        return send_error(req, 400, "bad_request", "cursor inválido");
    }
    limit = limit < 1 ? 1 : (limit > PAGE_MAX ? PAGE_MAX : limit);
    size_t total = lib_count();

    httpd_resp_set_status(req, "200 OK");
    httpd_resp_set_type(req, "application/json");
    if (httpd_resp_send_chunk(req, "{\"items\":[", HTTPD_RESP_USE_STRLEN) != ESP_OK) {
        return ESP_FAIL;
    }
    stream_ctx_t c = {.req = req, .first = true};
    lib_page((size_t)start, (size_t)limit, stream_item_cb, &c);
    if (c.failed) {
        return ESP_FAIL;
    }
    size_t next = (size_t)start + (size_t)limit;
    char tail[64];
    if (next < total) {
        snprintf(tail, sizeof(tail), "],\"next_cursor\":\"%u\",\"total\":%u}", (unsigned)next, (unsigned)total);
    } else {
        snprintf(tail, sizeof(tail), "],\"next_cursor\":null,\"total\":%u}", (unsigned)total);
    }
    httpd_resp_send_chunk(req, tail, HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(req, NULL, 0);
}

static void stream_playlist_cb(const char *name, size_t items, uint64_t bytes, void *ctx)
{
    stream_ctx_t *c = ctx;
    jbuf_t jb;
    jb_init(&jb, s_out, sizeof(s_out));
    bool f = true;
    jb_raw(&jb, c->first ? "{" : ",{");
    c->first = false;
    jb_key(&jb, &f, "playlist_id");
    jb_str(&jb, name);
    jb_key(&jb, &f, "name");
    jb_str(&jb, name);
    jb_key(&jb, &f, "item_count");
    jb_printf(&jb, "%u", (unsigned)items);
    jb_key(&jb, &f, "size_bytes");
    jb_printf(&jb, "%llu", (unsigned long long)bytes);
    jb_raw(&jb, "}");
    if (!c->failed && httpd_resp_send_chunk(c->req, s_out, (ssize_t)jb.len) != ESP_OK) {
        c->failed = true;
    }
}

static esp_err_t get_playlists(httpd_req_t *req)
{
    httpd_resp_set_status(req, "200 OK");
    httpd_resp_set_type(req, "application/json");
    if (httpd_resp_send_chunk(req, "{\"playlists\":[", HTTPD_RESP_USE_STRLEN) != ESP_OK) {
        return ESP_FAIL;
    }
    stream_ctx_t c = {.req = req, .first = true};
    lib_list_playlists(stream_playlist_cb, &c);
    if (c.failed) {
        return ESP_FAIL;
    }
    httpd_resp_send_chunk(req, "]}", HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t delete_item(httpd_req_t *req, const char *id)
{
    lib_err_t err = lib_delete_item(id);
    if (err != LIB_OK) {
        return send_error(req, 500, "io_error", "Não consegui apagar no cartão");
    }
    transfer_note_changed(false);
    return send_empty(req, 204);  // idempotente: ID desconhecido também é 204
}

static esp_err_t patch_item(httpd_req_t *req, const char *id)
{
    if (!read_body(req)) {
        return ESP_FAIL;
    }
    lib_item_t *it = malloc(sizeof(lib_item_t));
    if (it == NULL) {
        return send_error(req, 500, "no_memory", "Sem memória");
    }
    bool pinned;
    lib_err_t err;
    if (tjson_get_bool(s_body, "pinned", &pinned)) {
        err = lib_set_pinned(id, pinned, it);
    } else {
        err = lib_find(id, it) ? LIB_OK : LIB_NOT_FOUND;
    }
    esp_err_t ret;
    if (err == LIB_NOT_FOUND) {
        ret = send_error(req, 404, "not_found", "Item inexistente");
    } else if (err != LIB_OK) {
        ret = send_error(req, 500, "io_error", "Erro no cartão");
    } else {
        jbuf_t jb;
        jb_init(&jb, s_out, sizeof(s_out));
        item_json(&jb, it);
        ret = send_json(req, 200, s_out);
    }
    free(it);
    return ret;
}

static esp_err_t delete_playlist(httpd_req_t *req, const char *encoded)
{
    char name[LIB_PLAYLIST_MAX * 3];
    url_decode(encoded, name, sizeof(name));
    lib_err_t err = lib_delete_playlist(name);
    if (err == LIB_BAD_REQUEST) {
        return send_error(req, 400, "bad_request", "Playlist inválida");
    }
    if (err != LIB_OK) {
        return send_error(req, 500, "io_error", "Não consegui apagar a pasta inteira");
    }
    transfer_note_changed(false);
    return send_empty(req, 204);
}

// ---------------------------------------------------------------------------
// Envio retomável (§5.5)
// ---------------------------------------------------------------------------

static esp_err_t send_upload_created(httpd_req_t *req, int code, const char *status, const lib_upload_t *up)
{
    snprintf(s_out, sizeof(s_out), "{\"status\":\"%s\",\"upload_id\":\"%s\",\"offset\":%llu,\"chunk_bytes\":%d}",
             status, up->upload_id, (unsigned long long)up->offset, DEFAULT_CHUNK);
    return send_json(req, code, s_out);
}

static esp_err_t post_upload(httpd_req_t *req)
{
    if (!read_body(req)) {
        return ESP_FAIL;
    }
    lib_upload_t *up = calloc(1, sizeof(lib_upload_t));
    lib_item_t *it = malloc(sizeof(lib_item_t));
    if (up == NULL || it == NULL) {
        free(up);
        free(it);
        return send_error(req, 500, "no_memory", "Sem memória");
    }
    esp_err_t ret = ESP_OK;
    char kind[16] = "media";
    int64_t size = 0;
    tjson_get_string(s_body, "kind", kind, sizeof(kind));
    if (strcmp(kind, "media") != 0) {
        ret = send_error(req, 415, "unsupported", "No protótipo, só kind=media");
        goto done;
    }
    if (!tjson_get_string(s_body, "item_id", up->item_id, sizeof(up->item_id)) ||
        !tjson_get_int64(s_body, "size_bytes", &size) ||
        !tjson_get_string(s_body, "sha256", up->sha256, sizeof(up->sha256))) {
        ret = send_error(req, 400, "bad_request", "Corpo inválido");
        goto done;
    }
    for (char *p = up->sha256; *p; p++) {
        if (*p >= 'A' && *p <= 'F') {
            *p = (char)(*p - 'A' + 'a');
        }
    }
    bool sha_ok = strlen(up->sha256) == SHA256_HEX_LEN && strspn(up->sha256, "0123456789abcdef") == SHA256_HEX_LEN;
    if (!lib_valid_id(up->item_id) || !sha_ok) {
        ret = send_error(req, 400, "bad_request", "item_id ou sha256 inválido");
        goto done;
    }
    if (size <= 0 || (uint64_t)size > LIB_MAX_FILE) {
        ret = send_error(req, 413, "too_large", "Arquivo acima do limite de 1 GiB");
        goto done;
    }
    up->size_bytes = (uint64_t)size;

    // Já está no cartão, igual: nada a transferir.
    if (lib_find(up->item_id, it) && strcmp(it->sha256, up->sha256) == 0) {
        jbuf_t jb;
        jb_init(&jb, s_out, sizeof(s_out));
        jb_raw(&jb, "{\"status\":\"already_present\",\"item\":");
        item_json(&jb, it);
        jb_raw(&jb, "}");
        ret = send_json(req, 200, s_out);
        goto done;
    }
    // Envio parcial do mesmo arquivo: continua de onde parou.
    lib_upload_t *found = calloc(1, sizeof(lib_upload_t));
    if (found != NULL && lib_upload_find_item(up->item_id, up->sha256, found)) {
        ret = send_upload_created(req, 200, "resuming", found);
        free(found);
        goto done;
    }
    free(found);

    uint64_t total, free_bytes;
    free_space(&total, &free_bytes);
    if (up->size_bytes > free_bytes) {
        ret = send_error(req, 507, "insufficient_storage", "Sem espaço no cartão");
        goto done;
    }
    tjson_get_string(s_body, "metadata.playlist", up->playlist, sizeof(up->playlist));
    tjson_get_string(s_body, "metadata.title", up->title, sizeof(up->title));
    tjson_get_string(s_body, "metadata.artist", up->artist, sizeof(up->artist));
    tjson_get_string(s_body, "metadata.source_id", up->source_id, sizeof(up->source_id));
    up->duration_ms = -1;
    tjson_get_int64(s_body, "metadata.duration_ms", &up->duration_ms);
    tjson_get_bool(s_body, "metadata.pinned", &up->pinned);
    if (lib_upload_create(up) != LIB_OK) {
        ret = send_error(req, 500, "io_error", "Não consegui criar o arquivo no cartão");
        goto done;
    }
    ESP_LOGI(TAG, "Envio %s: %s - %s (%llu bytes).", up->upload_id, up->artist, up->title,
             (unsigned long long)up->size_bytes);
    ret = send_upload_created(req, 201, "created", up);
done:
    free(up);
    free(it);
    return ret;
}

static esp_err_t head_upload(httpd_req_t *req, const char *id)
{
    lib_upload_t *up = malloc(sizeof(lib_upload_t));
    if (up == NULL || !lib_upload_find(id, up)) {
        free(up);
        return send_empty(req, 404);
    }
    char off[24], len[24];
    snprintf(off, sizeof(off), "%llu", (unsigned long long)up->offset);
    snprintf(len, sizeof(len), "%llu", (unsigned long long)up->size_bytes);
    free(up);
    httpd_resp_set_hdr(req, "Upload-Offset", off);
    httpd_resp_set_hdr(req, "Upload-Length", len);
    return send_empty(req, 200);
}

// Recebe "want" bytes (ou menos, se a conexão cair). Devolve quantos vieram.
static size_t recv_some(httpd_req_t *req, uint8_t *buf, size_t want, bool *dropped)
{
    size_t got = 0;
    int timeouts = 0;
    while (got < want) {
        int n = httpd_req_recv(req, (char *)buf + got, want - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) {
            continue;
        }
        if (n <= 0) {
            *dropped = true;
            break;
        }
        got += (size_t)n;
    }
    return got;
}

static esp_err_t patch_upload(httpd_req_t *req, const char *id)
{
    lib_upload_t *up = malloc(sizeof(lib_upload_t));
    if (up == NULL) {
        return send_error(req, 500, "no_memory", "Sem memória");
    }
    esp_err_t ret = ESP_OK;
    char type[64] = "", offset_s[24] = "", off[24];
    if (!lib_upload_find(id, up)) {
        ret = send_error(req, 404, "not_found", "Envio inexistente");
        goto done;
    }
    httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type));
    type[strcspn(type, "; ")] = '\0';
    if (strcmp(type, "application/offset+octet-stream") != 0) {
        ret = send_error(req, 400, "bad_request", "Content-Type deve ser application/offset+octet-stream");
        goto done;
    }
    if (httpd_req_get_hdr_value_str(req, "Upload-Offset", offset_s, sizeof(offset_s)) != ESP_OK) {
        ret = send_error(req, 400, "bad_request", "Falta o cabeçalho Upload-Offset");
        goto done;
    }
    uint64_t offset = strtoull(offset_s, NULL, 10);
    if (offset != up->offset) {
        snprintf(off, sizeof(off), "%llu", (unsigned long long)up->offset);
        httpd_resp_set_hdr(req, "Upload-Offset", off);
        snprintf(s_out, sizeof(s_out), "{\"code\":\"offset_mismatch\",\"message\":\"Upload-Offset diferente do esperado\",\"offset\":%s}", off);
        ret = send_json(req, 409, s_out);
        goto done;
    }
    size_t len = req->content_len;
    if (len > MAX_CHUNK) {
        ret = send_error(req, 413, "too_large", "Bloco acima de 1 MiB");
        goto done;
    }
    if (offset + len > up->size_bytes) {
        ret = send_error(req, 413, "too_large", "O bloco passa do tamanho declarado");
        goto done;
    }

    bool dropped = false;
    size_t first = len < CHUNK_BUF ? len : CHUNK_BUF;
    size_t got = recv_some(req, s_chunk, first, &dropped);
    if (offset == 0 && got > 0 && !lib_is_audio(s_chunk, got)) {
        ret = send_error(req, 415, "unsupported", "Formato não suportado (esperado MP3)");
        goto done;
    }
    int fd = lib_upload_write_begin(up);
    if (fd < 0) {
        ret = send_error(req, 500, "io_error", "Não consegui abrir o arquivo no cartão");
        goto done;
    }
    lib_err_t err = LIB_OK;
    size_t done_bytes = 0;
    uint64_t t0 = transfer_now_ms();
    for (;;) {
        if (got > 0) {
            err = lib_upload_write_data(fd, up, s_chunk, got);
            if (err != LIB_OK) {
                break;
            }
            done_bytes += got;
        }
        if (dropped || done_bytes >= len) {
            break;
        }
        size_t want = len - done_bytes < CHUNK_BUF ? len - done_bytes : CHUNK_BUF;
        got = recv_some(req, s_chunk, want, &dropped);
    }
    int write_errno = errno;
    lib_err_t end_err = lib_upload_write_end(fd, up);  // salva o offset, mesmo depois de uma queda
    transfer_note_progress(up->title, up->offset, up->size_bytes, (uint32_t)done_bytes,
                           (uint32_t)(transfer_now_ms() - t0));
    if (dropped) {
        ESP_LOGW(TAG, "Conexão caiu no envio %s; parou em %llu bytes.", id, (unsigned long long)up->offset);
        ret = ESP_FAIL;  // fecha a conexão; o app pergunta o offset (HEAD) e continua
        goto done;
    }
    if (err != LIB_OK || end_err != LIB_OK) {
        bool full = write_errno == ENOSPC;
        ret = send_error(req, full ? 507 : 500, full ? "insufficient_storage" : "io_error",
                         full ? "Sem espaço no cartão" : "Erro ao gravar no cartão");
        goto done;
    }
    snprintf(off, sizeof(off), "%llu", (unsigned long long)up->offset);
    httpd_resp_set_hdr(req, "Upload-Offset", off);
    ret = send_empty(req, 204);
done:
    free(up);
    return ret;
}

static esp_err_t complete_upload(httpd_req_t *req, const char *id)
{
    lib_upload_t *up = malloc(sizeof(lib_upload_t));
    lib_item_t *it = malloc(sizeof(lib_item_t));
    esp_err_t ret;
    if (up == NULL || it == NULL) {
        ret = send_error(req, 500, "no_memory", "Sem memória");
    } else if (!lib_upload_find(id, up)) {
        ret = send_error(req, 404, "not_found", "Envio inexistente");
    } else {
        lib_err_t err = lib_upload_complete(up, it);
        if (err == LIB_INCOMPLETE) {
            snprintf(s_out, sizeof(s_out), "{\"code\":\"offset_mismatch\",\"message\":\"Envio incompleto\",\"offset\":%llu}",
                     (unsigned long long)up->offset);
            ret = send_json(req, 409, s_out);
        } else if (err == LIB_HASH_MISMATCH) {
            ESP_LOGW(TAG, "SHA-256 não confere no envio %s; o arquivo foi descartado.", id);
            ret = send_error(req, 422, "hash_mismatch", "SHA-256 não confere; envie o arquivo de novo");
        } else if (err != LIB_OK) {
            ret = send_error(req, 500, "io_error", "Erro ao guardar a música no cartão");
        } else {
            ESP_LOGI(TAG, "Recebida: %s", it->path);
            transfer_note_changed(true);
            jbuf_t jb;
            jb_init(&jb, s_out, sizeof(s_out));
            jb_raw(&jb, "{\"item\":");
            item_json(&jb, it);
            jb_raw(&jb, "}");
            ret = send_json(req, 201, s_out);
        }
    }
    free(up);
    free(it);
    return ret;
}

// ---------------------------------------------------------------------------
// Restante do §5.4 (mínimo no protótipo)
// ---------------------------------------------------------------------------

static esp_err_t post_sync_commit(httpd_req_t *req)
{
    if (!read_body(req)) {
        return ESP_FAIL;
    }
    int64_t version;
    if (tjson_get_int64(s_body, "version", &version)) {
        lib_set_applied_version(version);
    }
    snprintf(s_out, sizeof(s_out), "{\"applied_version\":%lld}", (long long)lib_applied_version());
    return send_json(req, 200, s_out);
}

static esp_err_t get_events(httpd_req_t *req)
{
    char after[24] = "0";
    query_value(req, "after_seq", after, sizeof(after));
    snprintf(s_out, sizeof(s_out), "{\"events\":[],\"next_seq\":%lld}", strtoll(after, NULL, 10));
    return send_json(req, 200, s_out);
}

// ---------------------------------------------------------------------------
// Roteamento: um tratador por método, que olha o caminho
// ---------------------------------------------------------------------------

static esp_err_t unauthorized(httpd_req_t *req)
{
    if (req->method == HTTP_HEAD) {
        return send_empty(req, 401);
    }
    return send_error(req, 401, "unauthorized", "Sem sessão ou token expirado");
}

static esp_err_t not_found(httpd_req_t *req)
{
    if (req->method == HTTP_HEAD) {
        return send_empty(req, 404);
    }
    return send_error(req, 404, "not_found", "Caminho inexistente");
}

static esp_err_t route(httpd_req_t *req)
{
    char path[CONFIG_HTTPD_MAX_URI_LEN + 1];
    req_path(req, path, sizeof(path));
    const char *p = path + strlen(PREFIX);
    int m = req->method;
    char id[LIB_ID_MAX];
    const char *rest = "";

    // Sem sessão.
    if (m == HTTP_GET && strcmp(p, "/info") == 0) {
        return get_info(req);
    }
    if (m == HTTP_POST && strcmp(p, "/session/challenge") == 0) {
        return post_challenge(req);
    }
    if (m == HTTP_POST && strcmp(p, "/session") == 0) {
        return post_session(req);
    }

    if (!authorized(req)) {
        return unauthorized(req);
    }
    if (m == HTTP_DELETE && strcmp(p, "/session") == 0) {
        return delete_session(req);
    }
    if (m == HTTP_GET && strcmp(p, "/state") == 0) {
        return get_state(req);
    }
    if (m == HTTP_GET && strcmp(p, "/items") == 0) {
        return get_items(req);
    }
    if (m == HTTP_GET && strcmp(p, "/playlists") == 0) {
        return get_playlists(req);
    }
    if (m == HTTP_POST && strcmp(p, "/uploads") == 0) {
        return post_upload(req);
    }
    if (strncmp(p, "/uploads/", 9) == 0) {
        if (!path_id(p, "/uploads/", id, LIB_UPLOAD_ID_MAX, &rest)) {
            return not_found(req);
        }
        if (m == HTTP_POST && strcmp(rest, "/complete") == 0) {
            return complete_upload(req, id);
        }
        if (rest[0] != '\0') {
            return not_found(req);
        }
        if (m == HTTP_HEAD) {
            return head_upload(req, id);
        }
        if (m == HTTP_PATCH) {
            return patch_upload(req, id);
        }
        if (m == HTTP_DELETE) {
            lib_upload_delete(id);
            return send_empty(req, 204);
        }
        return not_found(req);
    }
    if (strncmp(p, "/items/", 7) == 0) {
        if (!path_id(p, "/items/", id, sizeof(id), &rest) || rest[0] != '\0') {
            return not_found(req);
        }
        if (m == HTTP_DELETE) {
            return delete_item(req, id);
        }
        if (m == HTTP_PATCH) {
            return patch_item(req, id);
        }
        return not_found(req);
    }
    if (strncmp(p, "/playlists/", 11) == 0) {
        if (m == HTTP_DELETE) {
            return delete_playlist(req, p + 11);
        }
        if (m == HTTP_PUT) {
            return send_error(req, 501, "not_implemented", "No protótipo, a playlist é a pasta; envie e remova as músicas");
        }
        return not_found(req);
    }
    if (m == HTTP_POST && strcmp(p, "/sync/commit") == 0) {
        return post_sync_commit(req);
    }
    if (m == HTTP_GET && strcmp(p, "/events") == 0) {
        return get_events(req);
    }
    if ((m == HTTP_POST && strcmp(p, "/events/ack") == 0) || (m == HTTP_PUT && strcmp(p, "/settings") == 0)) {
        return send_empty(req, 204);
    }
    if (m == HTTP_POST && strcmp(p, "/firmware/install") == 0) {
        return send_error(req, 501, "not_implemented", "A atualização sem fio ainda não existe");
    }
    return not_found(req);
}

esp_err_t api_start(uint16_t port)
{
    if (s_server != NULL) {
        return ESP_OK;
    }
    s_chunk = malloc(CHUNK_BUF);
    if (s_chunk == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = port;
    config.stack_size = 8192;
    config.max_open_sockets = 4;       // um celular, até 4 conexões (docs/10 §5.7)
    config.lru_purge_enable = true;    // conexão esquecida pelo app não trava as novas
    config.recv_wait_timeout = 10;     // o cartão pode demorar ao alocar espaço
    config.send_wait_timeout = 10;
    config.max_uri_handlers = 8;
    config.uri_match_fn = httpd_uri_match_wildcard;
    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        free(s_chunk);
        s_chunk = NULL;
        return err;
    }
    const httpd_method_t methods[] = {HTTP_GET, HTTP_POST, HTTP_PUT, HTTP_PATCH, HTTP_DELETE, HTTP_HEAD};
    for (size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); i++) {
        httpd_uri_t uri = {.uri = PREFIX "/*", .method = methods[i], .handler = route};
        httpd_register_uri_handler(s_server, &uri);
    }
    return ESP_OK;
}

void api_stop(void)
{
    if (s_server != NULL) {
        httpd_stop(s_server);
        s_server = NULL;
    }
    free(s_chunk);
    s_chunk = NULL;
}
