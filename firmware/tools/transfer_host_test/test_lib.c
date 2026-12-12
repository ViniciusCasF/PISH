// Testes da lógica do componente transfer no computador.
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "library.h"
#include "session.h"
#include "sha256.h"
#include "tjson.h"

void lib_random(void *buf, size_t len) { for (size_t i = 0; i < len; i++) ((unsigned char *)buf)[i] = (unsigned char)rand(); }

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void hex_of(const void *d, size_t n, char *out) { uint8_t h[32]; sw_sha256(d, n, h); sw_sha256_to_hex(h, 32, out); }

static void collect(const lib_item_t *it, void *ctx) { FILE *f = ctx; fprintf(f, "%s|%s|%s|%s|%s|%llu|%s|%s|%d\n", it->item_id, it->path, it->playlist, it->title, it->artist, (unsigned long long)it->size_bytes, it->sha256, it->from_app ? "app" : "card", it->pinned); }
static void pl_cb(const char *name, size_t items, uint64_t bytes, void *ctx) { printf("  playlist %s: %zu músicas, %llu bytes\n", name, items, (unsigned long long)bytes); (*(int *)ctx)++; }

// Envia "data" em blocos, com uma queda (bloco pela metade) no bloco "drop_at".
static lib_err_t send_file(const char *item_id, const char *playlist, const char *artist, const char *title,
                           const uint8_t *data, size_t len, size_t chunk, int drop_at, lib_item_t *out) {
    char sha[65]; hex_of(data, len, sha);
    lib_upload_t up = {0}, again;
    if (lib_upload_find_item(item_id, sha, &up)) { printf("  retomando %s em %llu\n", up.upload_id, (unsigned long long)up.offset); }
    else {
        snprintf(up.item_id, sizeof up.item_id, "%s", item_id); up.size_bytes = len; snprintf(up.sha256, sizeof up.sha256, "%s", sha);
        snprintf(up.playlist, sizeof up.playlist, "%s", playlist); snprintf(up.artist, sizeof up.artist, "%s", artist);
        snprintf(up.title, sizeof up.title, "%s", title); up.duration_ms = 1000;
        CHECK(lib_upload_create(&up) == LIB_OK);
    }
    int n = 0;
    while (up.offset < len) {
        CHECK(lib_upload_find(up.upload_id, &again)); up = again;  // como o servidor: relê o registro a cada pedido
        int fd = lib_upload_write_begin(&up); CHECK(fd >= 0);
        size_t take = len - up.offset < chunk ? len - up.offset : chunk;
        if (n++ == drop_at) take /= 2;  // queda no meio do bloco
        CHECK(lib_upload_write_data(fd, &up, data + up.offset, take) == LIB_OK);
        CHECK(lib_upload_write_end(fd, &up) == LIB_OK);
    }
    CHECK(lib_upload_find(up.upload_id, &again)); up = again;
    return lib_upload_complete(&up, out);
}

int main(void) {
    // SHA-256 e HMAC (vetores conhecidos)
    char hex[65];
    hex_of("abc", 3, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
    uint8_t mac[32]; sw_hmac_sha256("key", 3, "The quick brown fox jumps over the lazy dog", 43, mac); sw_sha256_to_hex(mac, 32, hex);
    CHECK(strcmp(hex, "f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8") == 0);
    // Estado salvo no meio e retomado
    sha256_ctx_t a, b; sw_sha256_init(&a); sw_sha256_update(&a, "hello wor", 9);
    char st[SHA256_STATE_HEX_LEN + 1]; sw_sha256_state_to_hex(&a, st); CHECK(strlen(st) == SHA256_STATE_HEX_LEN);
    CHECK(sw_sha256_state_from_hex(&b, st)); sw_sha256_update(&b, "ld", 2); uint8_t h1[32], h2[32]; sw_sha256_final(&b, h1); sw_sha256("hello world", 11, h2); CHECK(memcmp(h1, h2, 32) == 0);

    // Prova do exemplo do docs/10 §5.8
    uint8_t key[32]; session_key_from_code("123456", key);
    const char *parts[] = {"app", "dn", "cn", "c-01"}; char proof[65]; session_proof(key, parts, 4, proof);
    CHECK(strcmp(proof, "48df8102d1bd4552ff380582a0c0049c8b3a2e42e7c512188819eff9984f5033") == 0);

    // JSON
    const char *js = "{ \"kind\":\"media\", \"x\": [1, {\"a\":2}], \"size_bytes\": 5136000123, \"sha256\": \"AB\","
                     " \"metadata\": {\"title\": \"Ol\\u00e1 \\\"mundo\\\" \\ud83c\\udfb5\", \"artist\":\"Ação\", \"pinned\": true, \"duration_ms\": 214000.0, \"origin\": null}}";
    char s[64]; int64_t v; bool bo;
    CHECK(tjson_get_string(js, "kind", s, sizeof s) && strcmp(s, "media") == 0);
    CHECK(tjson_get_int64(js, "size_bytes", &v) && v == 5136000123LL);
    CHECK(tjson_get_string(js, "metadata.title", s, sizeof s) && strcmp(s, "Olá \"mundo\" \xF0\x9F\x8E\xB5") == 0);
    CHECK(tjson_get_string(js, "metadata.artist", s, sizeof s) && strcmp(s, "Ação") == 0);
    CHECK(tjson_get_bool(js, "metadata.pinned", &bo) && bo);
    CHECK(tjson_get_int64(js, "metadata.duration_ms", &v) && v == 214000);
    CHECK(tjson_is_null(js, "metadata.origin"));
    CHECK(!tjson_get_string(js, "metadata.nada", s, sizeof s));
    CHECK(!tjson_get_string(js, "title", s, sizeof s));
    CHECK(tjson_get_string(js, "metadata.artist", s, 4) && strcmp(s, "Aç") == 0);  // corta sem quebrar o "ç"
    char out[128]; jbuf_t jb; jb_init(&jb, out, sizeof out); bool first = true;
    jb_raw(&jb, "{"); jb_key(&jb, &first, "t"); jb_str(&jb, "a\"b\\c\n\x01"); jb_key(&jb, &first, "n"); jb_str(&jb, NULL); jb_raw(&jb, "}");
    CHECK(strcmp(out, "{\"t\":\"a\\\"b\\\\c\\n\\u0001\",\"n\":null}") == 0);

    // Nomes
    lib_safe_name(" ..AC/DC: \"Back\" in Black?. ", "x", 120, s, sizeof s); CHECK(strcmp(s, "AC_DC_ _Back_ in Black_") == 0);
    lib_safe_name("...", "fb", 120, s, sizeof s); CHECK(strcmp(s, "fb") == 0);
    lib_safe_name("ééééé", "fb", 5, s, sizeof s); CHECK(strcmp(s, "éé") == 0);
    CHECK(lib_valid_id("sp-0123abc_X") && !lib_valid_id("a/b") && !lib_valid_id(""));
    { uint8_t mp3a[] = {'I','D','3',4}, mp3b[] = {0xFF, 0xFB, 0x90}, m4a[] = {0,0,0,0x20,'f','t','y','p'}, txt[] = "hello"; CHECK(lib_is_audio(mp3a, 4) && lib_is_audio(mp3b, 3) && lib_is_audio(m4a, 8) && !lib_is_audio(txt, 5)); }

    // Cartão falso
    system("rm -rf " STORAGE_MOUNT_POINT " && mkdir -p " STORAGE_MOUNT_POINT "/Rock " STORAGE_MOUNT_POINT "/Treino");
    system("printf 'ID3xxxx' > '" STORAGE_MOUNT_POINT "/Rock/Banda - Som.mp3'; printf 'ID3yy' > '" STORAGE_MOUNT_POINT "/solta.mp3'");
    CHECK(lib_init() == LIB_OK);
    CHECK(lib_refresh() == LIB_OK);
    CHECK(lib_count() == 2 && lib_playlist_count() == 1);

    // Envio com queda no meio, retomada e conferência
    size_t len = 700000; uint8_t *data = malloc(len); data[0] = 'I'; data[1] = 'D'; data[2] = '3';
    for (size_t i = 3; i < len; i++) data[i] = (uint8_t)(i * 7 + (i >> 9));
    lib_item_t it;
    CHECK(send_file("sp-aaa", "Treino", "Artista", "Música: 1", data, len, 262144, 1, &it) == LIB_OK);
    CHECK(strcmp(it.path, "Treino/Artista - Música_ 1.mp3") == 0);
    { char full[700]; snprintf(full, sizeof full, "%s/%s", STORAGE_MOUNT_POINT, it.path); FILE *f = fopen(full, "rb"); CHECK(f != NULL);
      uint8_t *back = malloc(len); CHECK(fread(back, 1, len, f) == len); CHECK(memcmp(back, data, len) == 0); fclose(f); free(back); }
    // Mesmo nome em outra música: " (2)"
    CHECK(send_file("sp-bbb", "Treino", "Artista", "Música: 1", data, 1000, 262144, -1, &it) == LIB_OK);
    CHECK(strcmp(it.path, "Treino/Artista - Música_ 1 (2).mp3") == 0);
    // Na raiz, sem artista
    CHECK(send_file("sp-ccc", "", "", "Raiz", data, 2000, 512, 2, &it) == LIB_OK && strcmp(it.path, "Raiz.mp3") == 0);
    // Hash errado
    { lib_upload_t up = {0}; snprintf(up.item_id, sizeof up.item_id, "sp-bad"); up.size_bytes = 10; memset(up.sha256, 'a', 64);
      CHECK(lib_upload_create(&up) == LIB_OK); int fd = lib_upload_write_begin(&up); lib_upload_write_data(fd, &up, data, 10); lib_upload_write_end(fd, &up);
      CHECK(lib_upload_complete(&up, &it) == LIB_HASH_MISMATCH); CHECK(!lib_upload_find(up.upload_id, &up)); }
    // Incompleto
    { lib_upload_t up = {0}; snprintf(up.item_id, sizeof up.item_id, "sp-inc"); up.size_bytes = 10; hex_of(data, 10, up.sha256);
      CHECK(lib_upload_create(&up) == LIB_OK); CHECK(lib_upload_complete(&up, &it) == LIB_INCOMPLETE); CHECK(lib_reserved_bytes() == 10); lib_upload_delete(up.upload_id); CHECK(lib_reserved_bytes() == 0); }

    CHECK(lib_count() == 5);
    printf("Lista:\n"); lib_page(0, 50, collect, stdout);
    int npl = 0; lib_list_playlists(pl_cb, &npl); CHECK(npl == 2);
    CHECK(lib_find("sp-aaa", &it) && it.from_app && strcmp(it.sha256, "") != 0);
    char cid[40]; { uint8_t h[32]; sw_sha256("Rock/Banda - Som.mp3", 20, h); char hx[65]; sw_sha256_to_hex(h, 32, hx); snprintf(cid, sizeof cid, "c-%.16s", hx); }
    CHECK(lib_find(cid, &it) && !it.from_app && strcmp(it.artist, "Banda") == 0 && strcmp(it.title, "Som") == 0 && strcmp(it.playlist, "Rock") == 0);
    // Fixar uma música copiada pelo computador
    CHECK(lib_set_pinned(cid, true, &it) == LIB_OK); CHECK(lib_find(cid, &it) && it.pinned && !it.from_app);
    // Remover
    CHECK(lib_delete_item("sp-ccc") == LIB_OK); CHECK(!lib_find("sp-ccc", &it)); CHECK(lib_delete_item("sp-ccc") == LIB_OK);
    CHECK(lib_delete_item(cid) == LIB_OK); { struct stat sb; CHECK(stat(STORAGE_MOUNT_POINT "/Rock", &sb) != 0); }  // pasta vazia some
    CHECK(lib_delete_playlist("Treino") == LIB_OK); CHECK(!lib_find("sp-aaa", &it)); CHECK(lib_delete_playlist("../x") == LIB_BAD_REQUEST);
    CHECK(lib_count() == 1);
    // Arquivo apagado por fora some do índice
    CHECK(send_file("sp-ddd", "X", "", "Y", data, 3000, 4096, -1, &it) == LIB_OK);
    unlink(STORAGE_MOUNT_POINT "/X/Y.mp3"); CHECK(lib_refresh() == LIB_OK); CHECK(!lib_find("sp-ddd", &it));
    // Limite de envios guardados: o mais antigo sai
    for (int i = 0; i < 18; i++) { lib_upload_t up = {0}; snprintf(up.item_id, sizeof up.item_id, "p%d", i); up.size_bytes = 5; memset(up.sha256, 'b', 64); CHECK(lib_upload_create(&up) == LIB_OK); }
    { int n = 0; DIR *d = opendir(STORAGE_MOUNT_POINT "/.soundwatch/up"); struct dirent *e; while ((e = readdir(d))) if (strstr(e->d_name, ".rec")) n++; closedir(d); CHECK(n == LIB_MAX_UPLOADS); }
    CHECK(lib_set_applied_version(42) == LIB_OK && lib_applied_version() == 42);
    lib_release();

    // Sessão
    session_reset("123456");
    char nonce[33], token[33], dproof[65]; uint32_t retry = 0;
    session_challenge(1000, nonce);
    const char *ap[] = {"app", nonce, "cn123", "c-01"}; session_proof(key, ap, 4, proof);
    session_open_req_t rq = {.client_id = "c-01", .client_nonce = "cn123", .device_nonce = nonce, .proof = proof};
    CHECK(session_open(&rq, 7, 2000, token, dproof, &retry) == 200);
    const char *dp[] = {"dev", "cn123", nonce}; char exp_dp[65]; session_proof(key, dp, 3, exp_dp); CHECK(strcmp(dproof, exp_dp) == 0);
    CHECK(session_open(&rq, 7, 2100, token, dproof, &retry) == 401);  // nonce já usado
    char auth[64]; snprintf(auth, sizeof auth, "Bearer %s", token);
    CHECK(session_check(auth, 7, 3000)); CHECK(!session_check(auth, 8, 3000)); CHECK(!session_check("Bearer x", 7, 3000));
    // Outro celular com sessão ativa: 423
    session_challenge(4000, nonce); const char *ap2[] = {"app", nonce, "zz", "c-02"}; session_proof(key, ap2, 4, proof);
    session_open_req_t rq2 = {.client_id = "c-02", .client_nonce = "zz", .device_nonce = nonce, .proof = proof};
    CHECK(session_open(&rq2, 9, 4000, token, dproof, &retry) == 423);
    // Expira em 15 min sem uso
    CHECK(!session_check(auth, 7, 3000 + 15 * 60 * 1000ULL + 1));
    // Espera progressiva
    for (int i = 0; i < 3; i++) { session_challenge(10000, nonce); rq2.device_nonce = nonce; rq2.proof = "00"; CHECK(session_open(&rq2, 9, 10000, token, dproof, &retry) == 401); }
    session_challenge(10100, nonce); rq2.device_nonce = nonce; CHECK(session_open(&rq2, 9, 10100, token, dproof, &retry) == 429 && retry == 1);
    // Desafio vencido
    session_reset("123456"); session_challenge(0, nonce); const char *ap3[] = {"app", nonce, "cn", "c-01"}; session_proof(key, ap3, 4, proof);
    rq.device_nonce = nonce; rq.client_nonce = "cn"; rq.proof = proof; CHECK(session_open(&rq, 7, 31000, token, dproof, &retry) == 401);

    printf(fails ? "%d FALHAS\n" : "tudo certo\n", fails);
    return fails != 0;
}
