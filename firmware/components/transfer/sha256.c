// SHA-256 (FIPS 180-4) e HMAC-SHA256 (RFC 2104). Ver sha256.h.

#include "sha256.h"

#include <stdio.h>
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void transform(sha256_ctx_t *ctx, const uint8_t *p)
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = ctx->state[0], b = ctx->state[1], c = ctx->state[2], d = ctx->state[3];
    uint32_t e = ctx->state[4], f = ctx->state[5], g = ctx->state[6], h = ctx->state[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = h + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
        uint32_t t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

void sw_sha256_init(sha256_ctx_t *ctx)
{
    static const uint32_t init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(ctx->state, init, sizeof(init));
    ctx->bit_len = 0;
    ctx->buf_len = 0;
}

void sw_sha256_update(sha256_ctx_t *ctx, const void *data, size_t len)
{
    const uint8_t *p = data;
    if (ctx->buf_len > 0) {
        size_t take = 64 - ctx->buf_len;
        if (take > len) {
            take = len;
        }
        memcpy(ctx->buf + ctx->buf_len, p, take);
        ctx->buf_len += (uint32_t)take;
        p += take;
        len -= take;
        if (ctx->buf_len < 64) {
            return;
        }
        transform(ctx, ctx->buf);
        ctx->bit_len += 512;
        ctx->buf_len = 0;
    }
    while (len >= 64) {
        transform(ctx, p);
        ctx->bit_len += 512;
        p += 64;
        len -= 64;
    }
    memcpy(ctx->buf, p, len);
    ctx->buf_len = (uint32_t)len;
}

void sw_sha256_final(sha256_ctx_t *ctx, uint8_t out[SHA256_BYTES])
{
    uint64_t total_bits = ctx->bit_len + (uint64_t)ctx->buf_len * 8;
    uint8_t pad[72] = {0x80};
    size_t pad_len = ctx->buf_len < 56 ? 56 - ctx->buf_len : 120 - ctx->buf_len;
    for (int i = 0; i < 8; i++) {
        pad[pad_len + i] = (uint8_t)(total_bits >> (56 - 8 * i));
    }
    sw_sha256_update(ctx, pad, pad_len + 8);
    for (int i = 0; i < 8; i++) {
        out[4 * i] = (uint8_t)(ctx->state[i] >> 24);
        out[4 * i + 1] = (uint8_t)(ctx->state[i] >> 16);
        out[4 * i + 2] = (uint8_t)(ctx->state[i] >> 8);
        out[4 * i + 3] = (uint8_t)ctx->state[i];
    }
}

void sw_sha256(const void *data, size_t len, uint8_t out[SHA256_BYTES])
{
    sha256_ctx_t ctx;
    sw_sha256_init(&ctx);
    sw_sha256_update(&ctx, data, len);
    sw_sha256_final(&ctx, out);
}

void sw_hmac_sha256(const void *key, size_t key_len, const void *msg, size_t msg_len, uint8_t out[SHA256_BYTES])
{
    uint8_t k[64] = {0};
    if (key_len > 64) {
        sw_sha256(key, key_len, k);
    } else {
        memcpy(k, key, key_len);
    }
    uint8_t ipad[64];
    uint8_t opad[64];
    for (int i = 0; i < 64; i++) {
        ipad[i] = k[i] ^ 0x36;
        opad[i] = k[i] ^ 0x5c;
    }
    uint8_t inner[SHA256_BYTES];
    sha256_ctx_t ctx;
    sw_sha256_init(&ctx);
    sw_sha256_update(&ctx, ipad, 64);
    sw_sha256_update(&ctx, msg, msg_len);
    sw_sha256_final(&ctx, inner);
    sw_sha256_init(&ctx);
    sw_sha256_update(&ctx, opad, 64);
    sw_sha256_update(&ctx, inner, SHA256_BYTES);
    sw_sha256_final(&ctx, out);
}

void sw_sha256_to_hex(const uint8_t *bytes, size_t len, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out[2 * i] = digits[bytes[i] >> 4];
        out[2 * i + 1] = digits[bytes[i] & 0xf];
    }
    out[2 * len] = '\0';
}

static int hex_value(char c)
{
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

static bool read_hex(const char **p, uint64_t *out, int digits)
{
    uint64_t v = 0;
    for (int i = 0; i < digits; i++) {
        int d = hex_value((*p)[i]);
        if (d < 0) {
            return false;
        }
        v = v << 4 | (uint64_t)d;
    }
    *p += digits;
    *out = v;
    return true;
}

void sw_sha256_state_to_hex(const sha256_ctx_t *ctx, char *out)
{
    char *p = out;
    for (int i = 0; i < 8; i++) {
        p += sprintf(p, "%08lx", (unsigned long)ctx->state[i]);
    }
    p += sprintf(p, "%08lx%08lx", (unsigned long)(ctx->bit_len >> 32), (unsigned long)(ctx->bit_len & 0xffffffffu));
    p += sprintf(p, "%04x", (unsigned)ctx->buf_len);
    sw_sha256_to_hex(ctx->buf, 64, p);
}

bool sw_sha256_state_from_hex(sha256_ctx_t *ctx, const char *hex)
{
    if (hex == NULL || strlen(hex) != SHA256_STATE_HEX_LEN) {
        return false;
    }
    const char *p = hex;
    uint64_t v;
    for (int i = 0; i < 8; i++) {
        if (!read_hex(&p, &v, 8)) {
            return false;
        }
        ctx->state[i] = (uint32_t)v;
    }
    if (!read_hex(&p, &v, 16)) {
        return false;
    }
    ctx->bit_len = v;
    if (!read_hex(&p, &v, 4) || v >= 64) {
        return false;
    }
    ctx->buf_len = (uint32_t)v;
    for (int i = 0; i < 64; i++) {
        if (!read_hex(&p, &v, 2)) {
            return false;
        }
        ctx->buf[i] = (uint8_t)v;
    }
    return true;
}
