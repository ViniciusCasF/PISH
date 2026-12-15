// Sessão da API local (Parte 4): desafio-resposta com a chave de pareamento.
// Contrato: docs/10 §5.3, com as regras do protótipo no §5.8.
//
// Protótipo: a chave sai do código de 6 dígitos mostrado na tela
// (chave = SHA-256("soundwatch-pairing:" + código)). Um celular por vez; o
// token vale para o IP de quem abriu a sessão e expira após 15 min sem uso.
// Depois de 3 provas erradas do mesmo IP, a espera cresce (1, 2, 4... até 60 s).
//
// Lógica pura (sem ESP-IDF): o relógio vem por parâmetro, em milissegundos,
// e os bytes aleatórios de lib_random().

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SESSION_NONCE_LEN   32   // caracteres hexadecimais
#define SESSION_TOKEN_LEN   32
#define SESSION_PROOF_LEN   64
#define SESSION_CHALLENGE_S 30
#define SESSION_IDLE_S      (15 * 60)

// Começa do zero com um código novo (ao entrar no modo de download).
void session_reset(const char *pairing_code);

// Prova = HMAC-SHA256(chave, partes concatenadas), em hexadecimal minúsculo.
void session_proof(const uint8_t key[32], const char *const *parts, size_t n, char out[SESSION_PROOF_LEN + 1]);
void session_key_from_code(const char *code, uint8_t key[32]);

// POST /session/challenge: novo nonce (vale 30 s).
void session_challenge(uint64_t now_ms, char nonce[SESSION_NONCE_LEN + 1]);

typedef struct {
    const char *client_id;
    const char *client_nonce;
    const char *device_nonce;
    const char *proof;
} session_open_req_t;

// POST /session. Devolve o código HTTP: 200 (token e device_proof
// preenchidos), 401 (desafio ou prova inválidos), 423 (outro celular com
// sessão ativa) ou 429 (espere "retry_after_s").
int session_open(const session_open_req_t *req, uint32_t ip, uint64_t now_ms, char token[SESSION_TOKEN_LEN + 1],
                 char device_proof[SESSION_PROOF_LEN + 1], uint32_t *retry_after_s);

// Confere "Authorization: Bearer <token>" e o IP. true = autorizado (e
// renova o prazo).
bool session_check(const char *authorization, uint32_t ip, uint64_t now_ms);

// Fecha a sessão (DELETE /session).
void session_close(void);

// Há uma sessão válida agora? Quando foi o último pedido autorizado?
bool session_active(uint64_t now_ms);
uint64_t session_last_used_ms(void);

#ifdef __cplusplus
}
#endif
