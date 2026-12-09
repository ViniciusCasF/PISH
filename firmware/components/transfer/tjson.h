// JSON mínimo para a API local (Parte 4).
//
// O ESP-IDF 6 tirou o cJSON do pacote padrão, e os corpos da API são
// pequenos e simples. Então aqui ficam só duas coisas:
// - leitura: buscar um campo por caminho ("client_id", "metadata.title");
// - escrita: montar a resposta num buffer, com os textos escapados.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Lê um texto. Devolve false se o campo não existe ou não é texto.
// O texto é cortado (sem quebrar caracteres UTF-8) se não couber.
bool tjson_get_string(const char *json, const char *path, char *out, size_t size);

// Lê um número inteiro (aceita "123" e 123.0). Devolve false se não existe.
bool tjson_get_int64(const char *json, const char *path, int64_t *out);

// Lê true ou false.
bool tjson_get_bool(const char *json, const char *path, bool *out);

// O campo existe e é null?
bool tjson_is_null(const char *json, const char *path);

// Buffer de saída. Se encher, "overflow" fica true e o resto é ignorado.
typedef struct {
    char *buf;
    size_t size;
    size_t len;
    bool overflow;
} jbuf_t;

void jb_init(jbuf_t *jb, char *buf, size_t size);
void jb_raw(jbuf_t *jb, const char *text);
void jb_printf(jbuf_t *jb, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void jb_str(jbuf_t *jb, const char *text);           // "texto", escapado; NULL vira null
void jb_key(jbuf_t *jb, bool *first, const char *key);  // ,"chave":

#ifdef __cplusplus
}
#endif
