// Músicas do cartão vistas pela API local (Parte 4).
//
// Regras do protótipo (docs/10 §5.8): cada pasta da raiz é uma playlist, com
// arquivos .mp3. O que o app enviou fica num índice no cartão
// (.soundwatch/index.tsv), com o ID, o título, o artista e o SHA-256. MP3
// copiados pelo computador também aparecem, com o ID "c-" + hash do caminho.
// Os envios em andamento ficam em .soundwatch/up/ (um registro por envio,
// com o offset e o estado do SHA-256) e .soundwatch/tmp/ (o arquivo parcial).
//
// Só usa as funções comuns de arquivo: roda igual nos testes do computador.
// Não é thread-safe: quem chama (o servidor HTTP) atende um pedido por vez.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sha256.h"
#include "storage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LIB_ID_MAX        65    // item_id: até 64 caracteres [A-Za-z0-9_-]
#define LIB_NAME_MAX      128   // título e artista
#define LIB_PLAYLIST_MAX  96
#define LIB_SOURCE_MAX    64
#define LIB_UPLOAD_ID_MAX 16
#define LIB_MAX_UPLOADS   16    // envios parciais guardados; o mais antigo sai
#define LIB_MAX_FILE      (1024ULL * 1024 * 1024)

typedef struct {
    char item_id[LIB_ID_MAX];
    char path[STORAGE_PATH_MAX];   // relativo ao cartão, com "/"
    char playlist[LIB_PLAYLIST_MAX];
    char title[LIB_NAME_MAX];
    char artist[LIB_NAME_MAX];
    uint64_t size_bytes;
    char sha256[SHA256_HEX_LEN + 1];  // "" = desconhecido (copiado pelo computador)
    bool from_app;                    // origin: "app" ou "card"
    bool pinned;
    int64_t duration_ms;              // -1 = desconhecida
    char source_id[LIB_SOURCE_MAX];
} lib_item_t;

typedef struct {
    char upload_id[LIB_UPLOAD_ID_MAX];
    char item_id[LIB_ID_MAX];
    uint64_t size_bytes;
    uint64_t offset;
    char sha256[SHA256_HEX_LEN + 1];
    uint32_t seq;                    // ordem de criação, para descartar o mais antigo
    sha256_ctx_t hash;               // hash dos bytes 0..offset
    char playlist[LIB_PLAYLIST_MAX];
    char title[LIB_NAME_MAX];
    char artist[LIB_NAME_MAX];
    char source_id[LIB_SOURCE_MAX];
    int64_t duration_ms;
    bool pinned;
} lib_upload_t;

typedef enum {
    LIB_OK = 0,
    LIB_NOT_FOUND,
    LIB_BAD_REQUEST,
    LIB_IO,             // erro de leitura ou gravação no cartão
    LIB_HASH_MISMATCH,
    LIB_INCOMPLETE,
    LIB_NO_MEMORY,
} lib_err_t;

// Prepara as pastas .soundwatch/, .soundwatch/tmp/ e .soundwatch/up/ no
// cartão (STORAGE_MOUNT_POINT). Chame com o cartão montado.
lib_err_t lib_init(void);

// Libera a lista de músicas guardada (ao sair do modo de download).
void lib_release(void);

// Relê a lista de MP3 do cartão e tira do índice o que sumiu.
lib_err_t lib_refresh(void);

// Músicas no cartão (da última lib_refresh) e quantas são playlists.
size_t lib_count(void);
size_t lib_playlist_count(void);

// Músicas start..start+count-1 da lista (em ordem natural do caminho), uma
// por chamada de "cb". O índice é lido uma vez só para a página inteira.
typedef void (*lib_item_cb)(const lib_item_t *item, void *ctx);
lib_err_t lib_page(size_t start, size_t count, lib_item_cb cb, void *ctx);

// Música "index" da lista.
bool lib_get(size_t index, lib_item_t *out);

// Procura pelo ID (do índice ou "c-..." de um MP3 copiado).
bool lib_find(const char *item_id, lib_item_t *out);

// Remove a música e, se a pasta ficar vazia, a pasta. Idempotente.
lib_err_t lib_delete_item(const char *item_id);

// Remove a pasta da playlist com tudo dentro.
lib_err_t lib_delete_playlist(const char *name);

lib_err_t lib_set_pinned(const char *item_id, bool pinned, lib_item_t *out);

// Playlists (pastas da raiz com músicas): nome, músicas e bytes.
typedef void (*lib_playlist_cb)(const char *name, size_t items, uint64_t bytes, void *ctx);
void lib_list_playlists(lib_playlist_cb cb, void *ctx);

// Bytes já reservados por envios em andamento (o que ainda falta chegar).
uint64_t lib_reserved_bytes(void);

// Envios. lib_upload_create preenche upload_id, seq e o hash inicial.
bool lib_upload_find(const char *upload_id, lib_upload_t *out);
bool lib_upload_find_item(const char *item_id, const char *sha256, lib_upload_t *out);
lib_err_t lib_upload_create(lib_upload_t *up);
lib_err_t lib_upload_save(const lib_upload_t *up);
lib_err_t lib_upload_delete(const char *upload_id);

// Lista os envios em andamento (para o GET /state).
typedef void (*lib_upload_cb)(const lib_upload_t *up, void *ctx);
void lib_list_uploads(lib_upload_cb cb, void *ctx);

// Grava um bloco: abre o parcial, corta no offset atual e escreve.
// lib_upload_write_begin devolve o descritor; lib_upload_write_data grava e
// atualiza o hash; lib_upload_write_end faz o fsync, fecha e salva o registro
// com o novo offset (também depois de uma queda no meio do bloco).
int lib_upload_write_begin(lib_upload_t *up);
lib_err_t lib_upload_write_data(int fd, lib_upload_t *up, const void *data, size_t len);
lib_err_t lib_upload_write_end(int fd, lib_upload_t *up);

// Confere o SHA-256 e move para <playlist>/<artista> - <título>.mp3.
// Com LIB_HASH_MISMATCH, o parcial e o registro já foram apagados.
lib_err_t lib_upload_complete(const lib_upload_t *up, lib_item_t *out);

// Os primeiros bytes são de MP3 ou AAC?
bool lib_is_audio(const uint8_t *data, size_t len);

// Nome válido no FAT32 (docs/10 §5.8): troca \ / : * ? " < > | e controles
// por "_", tira pontos e espaços das pontas e corta em "limit" bytes sem
// quebrar caracteres. Vazio ou começando com ponto vira "fallback".
void lib_safe_name(const char *in, const char *fallback, size_t limit, char *out, size_t size);

// item_id válido: 1 a 64 caracteres [A-Za-z0-9_-].
bool lib_valid_id(const char *id);

// Bytes aleatórios. Fornecida por quem usa a biblioteca: esp_fill_random no
// ESP32 (transfer.c) e os testes no computador.
void lib_random(void *buf, size_t len);

// Versão aplicada (POST /sync/commit), guardada no cartão.
int64_t lib_applied_version(void);
lib_err_t lib_set_applied_version(int64_t version);

#ifdef __cplusplus
}
#endif
