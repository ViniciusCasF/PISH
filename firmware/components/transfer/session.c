// Sessão da API local. Ver session.h.

#include "session.h"

#include <stdio.h>
#include <string.h>

#include "library.h"  // lib_random
#include "sha256.h"

#define MAX_CHALLENGES 4
#define MAX_FAIL_IPS   4

typedef struct {
    char nonce[SESSION_NONCE_LEN + 1];
    uint64_t expires_ms;
} challenge_t;

typedef struct {
    uint32_t ip;
    uint32_t fails;
    uint64_t last_ms;
} fail_t;

static uint8_t s_key[32];
static challenge_t s_challenges[MAX_CHALLENGES];
static fail_t s_fails[MAX_FAIL_IPS];
static struct {
    bool open;
    char token[SESSION_TOKEN_LEN + 1];
    char client_id[48];
    uint32_t ip;
    uint64_t last_ms;
} s_session;

static void random_hex(char *out, size_t hex_len)
{
    uint8_t rnd[32];
    lib_random(rnd, hex_len / 2);
    sw_sha256_to_hex(rnd, hex_len / 2, out);
}

// Comparação em tempo constante (não revela onde a prova errou).
static bool same(const char *a, const char *b)
{
    size_t la = strlen(a);
    size_t lb = strlen(b);
    unsigned diff = (unsigned)(la ^ lb);
    for (size_t i = 0; i < la && i < lb; i++) {
        diff |= (unsigned char)a[i] ^ (unsigned char)b[i];
    }
    return diff == 0;
}

void session_key_from_code(const char *code, uint8_t key[32])
{
    char text[64];
    snprintf(text, sizeof(text), "soundwatch-pairing:%s", code);
    sw_sha256(text, strlen(text), key);
}

void session_reset(const char *pairing_code)
{
    session_key_from_code(pairing_code, s_key);
    memset(s_challenges, 0, sizeof(s_challenges));
    memset(s_fails, 0, sizeof(s_fails));
    memset(&s_session, 0, sizeof(s_session));
}

void session_proof(const uint8_t key[32], const char *const *parts, size_t n, char out[SESSION_PROOF_LEN + 1])
{
    char msg[256];
    size_t len = 0;
    for (size_t i = 0; i < n; i++) {
        size_t l = strlen(parts[i]);
        if (len + l >= sizeof(msg)) {
            l = sizeof(msg) - 1 - len;
        }
        memcpy(msg + len, parts[i], l);
        len += l;
    }
    uint8_t mac[SHA256_BYTES];
    sw_hmac_sha256(key, 32, msg, len, mac);
    sw_sha256_to_hex(mac, SHA256_BYTES, out);
}

void session_challenge(uint64_t now_ms, char nonce[SESSION_NONCE_LEN + 1])
{
    // Ocupa um lugar vazio ou vencido; se não houver, o que vence primeiro.
    int slot = 0;
    for (int i = 0; i < MAX_CHALLENGES; i++) {
        if (s_challenges[i].nonce[0] == '\0' || s_challenges[i].expires_ms <= now_ms) {
            slot = i;
            break;
        }
        if (s_challenges[i].expires_ms < s_challenges[slot].expires_ms) {
            slot = i;
        }
    }
    random_hex(s_challenges[slot].nonce, SESSION_NONCE_LEN);
    s_challenges[slot].expires_ms = now_ms + SESSION_CHALLENGE_S * 1000ULL;
    memcpy(nonce, s_challenges[slot].nonce, SESSION_NONCE_LEN + 1);
}

static fail_t *fail_entry(uint32_t ip, bool create)
{
    fail_t *oldest = &s_fails[0];
    for (int i = 0; i < MAX_FAIL_IPS; i++) {
        if (s_fails[i].fails > 0 && s_fails[i].ip == ip) {
            return &s_fails[i];
        }
        if (s_fails[i].last_ms < oldest->last_ms) {
            oldest = &s_fails[i];
        }
    }
    if (!create) {
        return NULL;
    }
    memset(oldest, 0, sizeof(*oldest));
    oldest->ip = ip;
    return oldest;
}

static bool take_challenge(const char *nonce, uint64_t now_ms)
{
    for (int i = 0; i < MAX_CHALLENGES; i++) {
        if (s_challenges[i].nonce[0] != '\0' && strcmp(s_challenges[i].nonce, nonce) == 0) {
            bool valid = s_challenges[i].expires_ms > now_ms;
            memset(&s_challenges[i], 0, sizeof(s_challenges[i]));  // cada nonce vale uma vez
            return valid;
        }
    }
    return false;
}

int session_open(const session_open_req_t *req, uint32_t ip, uint64_t now_ms, char token[SESSION_TOKEN_LEN + 1],
                 char device_proof[SESSION_PROOF_LEN + 1], uint32_t *retry_after_s)
{
    fail_t *f = fail_entry(ip, false);
    if (f != NULL && f->fails >= 3) {
        uint32_t wait = f->fails - 3 >= 6 ? 60 : 1u << (f->fails - 3);
        if (now_ms - f->last_ms < wait * 1000ULL) {
            *retry_after_s = wait;
            return 429;
        }
    }
    if (!take_challenge(req->device_nonce, now_ms)) {
        return 401;
    }
    char expected[SESSION_PROOF_LEN + 1];
    const char *app_parts[] = {"app", req->device_nonce, req->client_nonce, req->client_id};
    session_proof(s_key, app_parts, 4, expected);
    char given[SESSION_PROOF_LEN + 1];
    size_t n = 0;
    for (; req->proof[n] != '\0' && n < SESSION_PROOF_LEN; n++) {
        char c = req->proof[n];
        given[n] = (c >= 'A' && c <= 'F') ? (char)(c - 'A' + 'a') : c;
    }
    given[n] = '\0';
    if (!same(expected, given) || req->proof[n] != '\0') {
        f = fail_entry(ip, true);
        f->fails++;
        f->last_ms = now_ms;
        return 401;
    }
    if (f != NULL) {
        memset(f, 0, sizeof(*f));
    }
    if (session_active(now_ms) && strcmp(s_session.client_id, req->client_id) != 0) {
        return 423;
    }
    s_session.open = true;
    random_hex(s_session.token, SESSION_TOKEN_LEN);
    snprintf(s_session.client_id, sizeof(s_session.client_id), "%s", req->client_id);
    s_session.ip = ip;
    s_session.last_ms = now_ms;
    memcpy(token, s_session.token, SESSION_TOKEN_LEN + 1);
    const char *dev_parts[] = {"dev", req->client_nonce, req->device_nonce};
    session_proof(s_key, dev_parts, 3, device_proof);
    return 200;
}

bool session_active(uint64_t now_ms)
{
    if (s_session.open && now_ms - s_session.last_ms > SESSION_IDLE_S * 1000ULL) {
        s_session.open = false;
    }
    return s_session.open;
}

bool session_check(const char *authorization, uint32_t ip, uint64_t now_ms)
{
    if (!session_active(now_ms) || authorization == NULL || strncmp(authorization, "Bearer ", 7) != 0) {
        return false;
    }
    if (!same(authorization + 7, s_session.token) || ip != s_session.ip) {
        return false;
    }
    s_session.last_ms = now_ms;
    return true;
}

void session_close(void)
{
    s_session.open = false;
}

uint64_t session_last_used_ms(void)
{
    return s_session.last_ms;
}
