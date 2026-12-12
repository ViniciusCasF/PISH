// SHA-256 e HMAC-SHA256 em C puro (Parte 4).
//
// Usados para conferir os arquivos recebidos e para o desafio-resposta da
// sessão (docs/10 §5.3 e §5.8). Ficam fora do mbedTLS de propósito: o
// estado do hash é salvo no cartão a cada bloco, para o envio continuar
// de onde parou mesmo depois de reiniciar, e o código roda igual nos
// testes do computador.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SHA256_BYTES     32
#define SHA256_HEX_LEN   64
// Estado salvo em texto: 8 palavras, contador de bits e o bloco pendente.
#define SHA256_STATE_HEX_LEN (8 * 8 + 16 + 4 + 128)

typedef struct {
    uint32_t state[8];
    uint64_t bit_len;   // bits já processados em blocos completos
    uint8_t buf[64];    // bloco ainda incompleto
    uint32_t buf_len;
} sha256_ctx_t;

void sw_sha256_init(sha256_ctx_t *ctx);
void sw_sha256_update(sha256_ctx_t *ctx, const void *data, size_t len);
void sw_sha256_final(sha256_ctx_t *ctx, uint8_t out[SHA256_BYTES]);
void sw_sha256(const void *data, size_t len, uint8_t out[SHA256_BYTES]);

void sw_hmac_sha256(const void *key, size_t key_len, const void *msg, size_t msg_len, uint8_t out[SHA256_BYTES]);

// Bytes em hexadecimal minúsculo (out precisa de 2 * len + 1).
void sw_sha256_to_hex(const uint8_t *bytes, size_t len, char *out);

// Salva e lê o estado do hash como texto (out precisa de SHA256_STATE_HEX_LEN + 1).
void sw_sha256_state_to_hex(const sha256_ctx_t *ctx, char *out);
bool sw_sha256_state_from_hex(sha256_ctx_t *ctx, const char *hex);

#ifdef __cplusplus
}
#endif
