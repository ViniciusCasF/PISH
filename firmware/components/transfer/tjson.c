// JSON mínimo. Ver tjson.h.

#include "tjson.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 8

static const char *skip_ws(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
        p++;
    }
    return p;
}

// Pula um texto entre aspas. p aponta para a aspa de abertura.
static const char *skip_string(const char *p)
{
    p++;
    while (*p != '\0' && *p != '"') {
        if (*p == '\\' && p[1] != '\0') {
            p++;
        }
        p++;
    }
    return *p == '"' ? p + 1 : NULL;
}

static const char *skip_value(const char *p, int depth);

static const char *skip_container(const char *p, int depth)
{
    char close = *p == '{' ? '}' : ']';
    bool object = *p == '{';
    if (depth > MAX_DEPTH) {
        return NULL;
    }
    p = skip_ws(p + 1);
    if (*p == close) {
        return p + 1;
    }
    for (;;) {
        if (object) {
            if (*p != '"' || (p = skip_string(p)) == NULL) {
                return NULL;
            }
            p = skip_ws(p);
            if (*p != ':') {
                return NULL;
            }
            p = skip_ws(p + 1);
        }
        if ((p = skip_value(p, depth + 1)) == NULL) {
            return NULL;
        }
        p = skip_ws(p);
        if (*p == ',') {
            p = skip_ws(p + 1);
            continue;
        }
        return *p == close ? p + 1 : NULL;
    }
}

static const char *skip_value(const char *p, int depth)
{
    p = skip_ws(p);
    if (*p == '"') {
        return skip_string(p);
    }
    if (*p == '{' || *p == '[') {
        return skip_container(p, depth);
    }
    // Número, true, false ou null.
    const char *start = p;
    while (*p != '\0' && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n' && *p != '\r' &&
           *p != '\t') {
        p++;
    }
    return p > start ? p : NULL;
}

// Compara a chave entre aspas (sem escapes) com key[0..key_len).
static bool key_equals(const char *quoted, const char *key, size_t key_len)
{
    const char *k = quoted + 1;
    return strncmp(k, key, key_len) == 0 && k[key_len] == '"';
}

// Acha o valor do caminho "a.b.c". Devolve o início do valor ou NULL.
static const char *find(const char *json, const char *path)
{
    if (json == NULL || path == NULL) {
        return NULL;
    }
    const char *p = skip_ws(json);
    while (*path != '\0') {
        if (*p != '{') {
            return NULL;
        }
        const char *dot = strchr(path, '.');
        size_t key_len = dot ? (size_t)(dot - path) : strlen(path);
        p = skip_ws(p + 1);
        const char *found = NULL;
        while (*p == '"') {
            const char *key = p;
            if ((p = skip_string(p)) == NULL) {
                return NULL;
            }
            p = skip_ws(p);
            if (*p != ':') {
                return NULL;
            }
            p = skip_ws(p + 1);
            if (key_equals(key, path, key_len)) {
                found = p;
                break;
            }
            if ((p = skip_value(p, 1)) == NULL) {
                return NULL;
            }
            p = skip_ws(p);
            if (*p == ',') {
                p = skip_ws(p + 1);
            }
        }
        if (found == NULL) {
            return NULL;
        }
        p = found;
        path += key_len;
        if (*path == '.') {
            path++;
        }
    }
    return p;
}

static void put_utf8(char *out, size_t size, size_t *n, uint32_t cp)
{
    char tmp[4];
    size_t len;
    if (cp < 0x80) {
        tmp[0] = (char)cp;
        len = 1;
    } else if (cp < 0x800) {
        tmp[0] = (char)(0xC0 | cp >> 6);
        tmp[1] = (char)(0x80 | (cp & 0x3F));
        len = 2;
    } else if (cp < 0x10000) {
        tmp[0] = (char)(0xE0 | cp >> 12);
        tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[2] = (char)(0x80 | (cp & 0x3F));
        len = 3;
    } else {
        tmp[0] = (char)(0xF0 | cp >> 18);
        tmp[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        tmp[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[3] = (char)(0x80 | (cp & 0x3F));
        len = 4;
    }
    if (*n + len < size) {  // não quebra o caractere no corte
        memcpy(out + *n, tmp, len);
        *n += len;
    }
}

static bool read_hex4(const char *p, uint32_t *out)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        int d = (c >= '0' && c <= '9') ? c - '0'
                : (c >= 'a' && c <= 'f') ? c - 'a' + 10
                : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
        if (d < 0) {
            return false;
        }
        v = v << 4 | (uint32_t)d;
    }
    *out = v;
    return true;
}

bool tjson_get_string(const char *json, const char *path, char *out, size_t size)
{
    const char *p = find(json, path);
    if (p == NULL || *p != '"' || size == 0) {
        return false;
    }
    p++;
    size_t n = 0;
    while (*p != '\0' && *p != '"') {
        uint32_t cp;
        if (*p == '\\') {
            p++;
            switch (*p) {
            case 'n': cp = '\n'; break;
            case 'r': cp = '\r'; break;
            case 't': cp = '\t'; break;
            case 'b': cp = '\b'; break;
            case 'f': cp = '\f'; break;
            case 'u':
                if (!read_hex4(p + 1, &cp)) {
                    return false;
                }
                p += 4;
                if (cp >= 0xD800 && cp <= 0xDBFF && p[1] == '\\' && p[2] == 'u') {
                    uint32_t low;
                    if (read_hex4(p + 3, &low) && low >= 0xDC00 && low <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                        p += 6;
                    }
                }
                break;
            case '\0':
                return false;
            default: cp = (unsigned char)*p; break;  // \" \\ \/
            }
            p++;
            put_utf8(out, size, &n, cp);
            continue;
        }
        // Copia o caractere UTF-8 inteiro, ou nada se não couber.
        size_t len = 1;
        unsigned char c = (unsigned char)*p;
        if (c >= 0xF0) {
            len = 4;
        } else if (c >= 0xE0) {
            len = 3;
        } else if (c >= 0xC0) {
            len = 2;
        }
        for (size_t i = 1; i < len; i++) {
            if (p[i] == '\0') {
                len = i;
                break;
            }
        }
        if (n + len < size) {
            memcpy(out + n, p, len);
            n += len;
        }
        p += len;
    }
    if (*p != '"') {
        return false;
    }
    out[n] = '\0';
    return true;
}

bool tjson_get_int64(const char *json, const char *path, int64_t *out)
{
    const char *p = find(json, path);
    if (p == NULL) {
        return false;
    }
    if (*p == '"') {
        p++;
    }
    if (*p != '-' && (*p < '0' || *p > '9')) {
        return false;
    }
    char *end;
    double d = strtod(p, &end);
    if (end == p) {
        return false;
    }
    long long whole = strtoll(p, NULL, 10);
    // Números grandes (tamanho de arquivo) não passam pelo double.
    *out = (*end == '.' || *end == 'e' || *end == 'E') ? (int64_t)d : (int64_t)whole;
    return true;
}

bool tjson_get_bool(const char *json, const char *path, bool *out)
{
    const char *p = find(json, path);
    if (p == NULL) {
        return false;
    }
    if (strncmp(p, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (strncmp(p, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

bool tjson_is_null(const char *json, const char *path)
{
    const char *p = find(json, path);
    return p != NULL && strncmp(p, "null", 4) == 0;
}

void jb_init(jbuf_t *jb, char *buf, size_t size)
{
    jb->buf = buf;
    jb->size = size;
    jb->len = 0;
    jb->overflow = false;
    if (size > 0) {
        buf[0] = '\0';
    }
}

static void jb_append(jbuf_t *jb, const char *text, size_t len)
{
    if (jb->overflow) {
        return;
    }
    if (jb->len + len + 1 > jb->size) {
        jb->overflow = true;
        return;
    }
    memcpy(jb->buf + jb->len, text, len);
    jb->len += len;
    jb->buf[jb->len] = '\0';
}

void jb_raw(jbuf_t *jb, const char *text)
{
    jb_append(jb, text, strlen(text));
}

void jb_printf(jbuf_t *jb, const char *fmt, ...)
{
    char tmp[96];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        jb->overflow = true;
        return;
    }
    jb_append(jb, tmp, (size_t)n);
}

void jb_str(jbuf_t *jb, const char *text)
{
    if (text == NULL) {
        jb_raw(jb, "null");
        return;
    }
    jb_append(jb, "\"", 1);
    const char *start = text;
    for (const char *p = text; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c != '"' && c != '\\' && c >= 0x20) {
            continue;
        }
        jb_append(jb, start, (size_t)(p - start));
        char esc[8];
        switch (c) {
        case '"': strcpy(esc, "\\\""); break;
        case '\\': strcpy(esc, "\\\\"); break;
        case '\n': strcpy(esc, "\\n"); break;
        case '\r': strcpy(esc, "\\r"); break;
        case '\t': strcpy(esc, "\\t"); break;
        default: snprintf(esc, sizeof(esc), "\\u%04x", c); break;
        }
        jb_raw(jb, esc);
        start = p + 1;
    }
    jb_raw(jb, start);
    jb_append(jb, "\"", 1);
}

void jb_key(jbuf_t *jb, bool *first, const char *key)
{
    if (!*first) {
        jb_append(jb, ",", 1);
    }
    *first = false;
    jb_str(jb, key);
    jb_append(jb, ":", 1);
}
