// Músicas do cartão vistas pela API local. Ver library.h.

#include "library.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define META_DIR    STORAGE_MOUNT_POINT "/.soundwatch"
#define TMP_DIR     META_DIR "/tmp"
#define UP_DIR      META_DIR "/up"
#define INDEX_FILE  META_DIR "/index.tsv"
#define INDEX_NEW   META_DIR "/index.new"
#define STATE_FILE  META_DIR "/state.txt"
#define ROOT_LEN    (sizeof(STORAGE_MOUNT_POINT) - 1)
#define LINE_MAX_LEN 1024
#define FOLDER_LIMIT 80    // bytes no nome da pasta
#define FILE_LIMIT   120   // bytes no nome do arquivo, sem o ".mp3"

static char **s_tracks;    // caminhos completos, em ordem natural
static size_t s_count;
static size_t s_playlists;
static bool s_dirty = true;

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

// Junta até 4 textos em "out", cortando se não couber (sem o aviso de
// truncamento do snprintf, que o ESP-IDF trata como erro).
static void join(char *out, size_t size, const char *a, const char *b, const char *c, const char *d)
{
    const char *parts[] = {a, b, c, d};
    size_t n = 0;
    for (int i = 0; i < 4; i++) {
        for (const char *p = parts[i]; p != NULL && *p != '\0' && n + 1 < size; p++) {
            out[n++] = *p;
        }
    }
    out[n] = '\0';
}

static void copy_str(char *out, size_t size, const char *in)
{
    join(out, size, in, NULL, NULL, NULL);
}

static const char *rel_path(const char *full)
{
    return strncmp(full, STORAGE_MOUNT_POINT "/", ROOT_LEN + 1) == 0 ? full + ROOT_LEN + 1 : full;
}

static void full_path(const char *rel, char *out, size_t size)
{
    join(out, size, STORAGE_MOUNT_POINT, "/", rel, NULL);
}

static bool file_exists(const char *full)
{
    struct stat st;
    return stat(full, &st) == 0 && S_ISREG(st.st_mode);
}

static uint64_t file_size(const char *full)
{
    struct stat st;
    return stat(full, &st) == 0 ? (uint64_t)st.st_size : 0;
}

// Copia trocando tabulações e quebras de linha por espaço (o índice é uma
// linha por música, com os campos separados por tabulação).
static void clean_field(const char *in, char *out, size_t size)
{
    size_t n = 0;
    for (; in != NULL && *in != '\0' && n + 1 < size; in++) {
        out[n++] = (*in == '\t' || *in == '\n' || *in == '\r') ? ' ' : *in;
    }
    out[n] = '\0';
}

// Corta em "limit" bytes sem quebrar um caractere UTF-8.
static void cut_utf8(char *s, size_t limit)
{
    size_t len = strlen(s);
    if (len <= limit) {
        return;
    }
    size_t cut = limit;
    while (cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) {
        cut--;  // s[cut] é continuação: recua até o começo do caractere
    }
    s[cut] = '\0';
}

void lib_safe_name(const char *in, const char *fallback, size_t limit, char *out, size_t size)
{
    char tmp[256];
    size_t n = 0;
    for (const char *p = in ? in : ""; *p != '\0' && n + 1 < sizeof(tmp); p++) {
        unsigned char c = (unsigned char)*p;
        bool bad = c < 0x20 || c == 0x7F || strchr("\\/:*?\"<>|", c) != NULL;
        tmp[n++] = bad ? '_' : (char)c;
    }
    tmp[n] = '\0';
    // Pontas: espaços e pontos (como o strip do simulador).
    char *start = tmp;
    while (*start == ' ' || *start == '.') {
        start++;
    }
    size_t len = strlen(start);
    while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '.')) {
        start[--len] = '\0';
    }
    cut_utf8(start, limit);
    len = strlen(start);
    while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '.')) {
        start[--len] = '\0';
    }
    if (len == 0 || start[0] == '.') {
        snprintf(out, size, "%s", fallback);
    } else {
        snprintf(out, size, "%s", start);
    }
}

bool lib_valid_id(const char *id)
{
    size_t len = id ? strlen(id) : 0;
    if (len == 0 || len > 64) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        char c = id[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                  c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool lib_is_audio(const uint8_t *d, size_t len)
{
    if (len >= 3 && d[0] == 'I' && d[1] == 'D' && d[2] == '3') {
        return true;  // MP3 com etiqueta ID3
    }
    if (len >= 2 && d[0] == 0xFF && (d[1] & 0xE0) == 0xE0) {
        return true;  // quadro MPEG (MP3) ou AAC em ADTS
    }
    return len >= 8 && memcmp(d + 4, "ftyp", 4) == 0;  // M4A
}

// ---------------------------------------------------------------------------
// Índice: uma linha por música enviada pelo app
//   item_id  caminho  playlist  título  artista  bytes  sha256  origem  fixada  duração  fonte
// ---------------------------------------------------------------------------

static void write_index_line(FILE *f, const lib_item_t *it)
{
    char playlist[LIB_PLAYLIST_MAX], title[LIB_NAME_MAX], artist[LIB_NAME_MAX], source[LIB_SOURCE_MAX];
    clean_field(it->playlist, playlist, sizeof(playlist));
    clean_field(it->title, title, sizeof(title));
    clean_field(it->artist, artist, sizeof(artist));
    clean_field(it->source_id, source, sizeof(source));
    fprintf(f, "%s\t%s\t%s\t%s\t%s\t%llu\t%s\t%s\t%d\t%lld\t%s\n", it->item_id, it->path, playlist, title, artist,
            (unsigned long long)it->size_bytes, it->sha256, it->from_app ? "app" : "card", it->pinned ? 1 : 0,
            (long long)it->duration_ms, source);
}

// Divide a linha nos campos (in place). Devolve false se faltar campo.
static bool parse_index_line(char *line, lib_item_t *it)
{
    char *field[11];
    int n = 0;
    char *p = line;
    while (n < 11) {
        field[n++] = p;
        char *tab = strchr(p, '\t');
        if (tab == NULL) {
            break;
        }
        *tab = '\0';
        p = tab + 1;
    }
    if (n < 11) {
        return false;
    }
    char *nl = strpbrk(field[10], "\r\n");
    if (nl) {
        *nl = '\0';
    }
    memset(it, 0, sizeof(*it));
    snprintf(it->item_id, sizeof(it->item_id), "%s", field[0]);
    snprintf(it->path, sizeof(it->path), "%s", field[1]);
    snprintf(it->playlist, sizeof(it->playlist), "%s", field[2]);
    snprintf(it->title, sizeof(it->title), "%s", field[3]);
    snprintf(it->artist, sizeof(it->artist), "%s", field[4]);
    it->size_bytes = strtoull(field[5], NULL, 10);
    snprintf(it->sha256, sizeof(it->sha256), "%s", field[6]);
    it->from_app = strcmp(field[7], "app") == 0;
    it->pinned = atoi(field[8]) != 0;
    it->duration_ms = strtoll(field[9], NULL, 10);
    snprintf(it->source_id, sizeof(it->source_id), "%s", field[10]);
    return it->item_id[0] != '\0' && it->path[0] != '\0';
}

// Percorre o índice. "cb" devolve false para parar. "pos" é a posição da
// linha no arquivo.
typedef bool (*index_cb)(lib_item_t *it, long pos, void *ctx);

static void index_each(index_cb cb, void *ctx)
{
    FILE *f = fopen(INDEX_FILE, "r");
    if (f == NULL) {
        return;
    }
    char *line = malloc(LINE_MAX_LEN);
    lib_item_t *it = malloc(sizeof(lib_item_t));
    if (line && it) {
        long pos = ftell(f);
        while (fgets(line, LINE_MAX_LEN, f) != NULL) {
            if (parse_index_line(line, it) && !cb(it, pos, ctx)) {
                break;
            }
            pos = ftell(f);
        }
    }
    free(line);
    free(it);
    fclose(f);
}

static bool read_index_at(long pos, lib_item_t *out)
{
    FILE *f = fopen(INDEX_FILE, "r");
    if (f == NULL) {
        return false;
    }
    char *line = malloc(LINE_MAX_LEN);
    bool ok = line && fseek(f, pos, SEEK_SET) == 0 && fgets(line, LINE_MAX_LEN, f) && parse_index_line(line, out);
    free(line);
    fclose(f);
    return ok;
}

typedef struct {
    const char *id;
    lib_item_t *out;
    bool found;
} find_id_ctx_t;

static bool find_id_cb(lib_item_t *it, long pos, void *ctx)
{
    find_id_ctx_t *c = ctx;
    if (strcmp(it->item_id, c->id) == 0) {
        *c->out = *it;
        c->found = true;
        return false;
    }
    return true;
}

static bool index_find_id(const char *id, lib_item_t *out)
{
    find_id_ctx_t c = {.id = id, .out = out};
    index_each(find_id_cb, &c);
    return c.found;
}

// Reescreve o índice sem as linhas em que "drop" devolve true. O arquivo novo
// só substitui o antigo depois de completo (lib_init recupera uma troca
// interrompida).
typedef bool (*drop_fn)(const lib_item_t *it, void *ctx);

static lib_err_t index_rewrite(drop_fn drop, void *ctx, const lib_item_t *append)
{
    FILE *in = fopen(INDEX_FILE, "r");
    FILE *out = fopen(INDEX_NEW, "w");
    if (out == NULL) {
        if (in) {
            fclose(in);
        }
        return LIB_IO;
    }
    char *line = malloc(LINE_MAX_LEN);
    char *copy = malloc(LINE_MAX_LEN);
    lib_item_t *it = malloc(sizeof(lib_item_t));
    lib_err_t err = (line && copy && it) ? LIB_OK : LIB_NO_MEMORY;
    if (err == LIB_OK && in != NULL) {
        while (fgets(line, LINE_MAX_LEN, in) != NULL) {
            memcpy(copy, line, LINE_MAX_LEN);
            if (!parse_index_line(copy, it)) {
                continue;  // linha estragada: some
            }
            if (drop != NULL && drop(it, ctx)) {
                continue;
            }
            write_index_line(out, it);
        }
    }
    if (err == LIB_OK && append != NULL) {
        write_index_line(out, append);
    }
    free(line);
    free(copy);
    free(it);
    if (in) {
        fclose(in);
    }
    if (fflush(out) != 0 || fsync(fileno(out)) != 0) {
        err = LIB_IO;
    }
    fclose(out);
    if (err != LIB_OK) {
        unlink(INDEX_NEW);
        return err;
    }
    unlink(INDEX_FILE);
    return rename(INDEX_NEW, INDEX_FILE) == 0 ? LIB_OK : LIB_IO;
}

static bool drop_id(const lib_item_t *it, void *ctx)
{
    return strcmp(it->item_id, (const char *)ctx) == 0;
}

static bool drop_missing(const lib_item_t *it, void *ctx)
{
    char full[STORAGE_PATH_MAX];
    full_path(it->path, full, sizeof(full));
    if (!file_exists(full)) {
        (*(int *)ctx)++;
        return true;
    }
    return false;
}

static bool drop_playlist(const lib_item_t *it, void *ctx)
{
    return strcmp(it->playlist, (const char *)ctx) == 0;
}

// ---------------------------------------------------------------------------
// Lista do cartão
// ---------------------------------------------------------------------------

lib_err_t lib_init(void)
{
    mkdir(META_DIR, 0775);
    mkdir(TMP_DIR, 0775);
    mkdir(UP_DIR, 0775);
    struct stat st;
    if (stat(META_DIR, &st) != 0 || !S_ISDIR(st.st_mode)) {
        return LIB_IO;
    }
    // Uma troca do índice interrompida no meio: o novo está completo.
    if (!file_exists(INDEX_FILE) && file_exists(INDEX_NEW)) {
        rename(INDEX_NEW, INDEX_FILE);
    }
    s_dirty = true;
    return LIB_OK;
}

void lib_release(void)
{
    storage_free_tracks(s_tracks, s_count);
    s_tracks = NULL;
    s_count = 0;
    s_playlists = 0;
    s_dirty = true;
}

// Primeira pasta do caminho relativo ("" se o arquivo está na raiz).
static size_t folder_len(const char *rel)
{
    const char *slash = strchr(rel, '/');
    return slash ? (size_t)(slash - rel) : 0;
}

lib_err_t lib_refresh(void)
{
    int dropped = 0;
    if (file_exists(INDEX_FILE)) {
        // Só reescreve se alguma música do índice sumiu do cartão.
        lib_item_t *it = malloc(sizeof(lib_item_t));
        char *line = malloc(LINE_MAX_LEN);
        FILE *f = fopen(INDEX_FILE, "r");
        if (it && line && f) {
            while (fgets(line, LINE_MAX_LEN, f) != NULL) {
                char full[STORAGE_PATH_MAX];
                if (parse_index_line(line, it)) {
                    full_path(it->path, full, sizeof(full));
                    if (!file_exists(full)) {
                        dropped++;
                        break;
                    }
                }
            }
        }
        if (f) {
            fclose(f);
        }
        free(it);
        free(line);
        if (dropped > 0) {
            dropped = 0;
            index_rewrite(drop_missing, &dropped, NULL);
        }
    }

    storage_free_tracks(s_tracks, s_count);
    s_tracks = NULL;
    s_count = 0;
    s_playlists = 0;
    if (storage_find_tracks(&s_tracks, &s_count) != ESP_OK) {
        return LIB_NO_MEMORY;
    }
    // As músicas da mesma pasta ficam juntas na ordem natural.
    const char *last = NULL;
    size_t last_len = 0;
    for (size_t i = 0; i < s_count; i++) {
        const char *rel = rel_path(s_tracks[i]);
        size_t len = folder_len(rel);
        if (len > 0 && (last == NULL || len != last_len || strncmp(rel, last, len) != 0)) {
            s_playlists++;
            last = rel;
            last_len = len;
        }
    }
    s_dirty = false;
    return LIB_OK;
}

static void ensure_fresh(void)
{
    if (s_dirty) {
        lib_refresh();
    }
}

size_t lib_count(void)
{
    ensure_fresh();
    return s_count;
}

size_t lib_playlist_count(void)
{
    ensure_fresh();
    return s_playlists;
}

// Item de um MP3 que não está no índice (copiado pelo computador).
static void card_item(const char *rel, lib_item_t *it)
{
    memset(it, 0, sizeof(*it));
    uint8_t digest[SHA256_BYTES];
    sw_sha256(rel, strlen(rel), digest);
    char hex[SHA256_HEX_LEN + 1];
    sw_sha256_to_hex(digest, SHA256_BYTES, hex);
    snprintf(it->item_id, sizeof(it->item_id), "c-%.16s", hex);
    snprintf(it->path, sizeof(it->path), "%s", rel);
    size_t flen = folder_len(rel);
    if (flen > 0) {
        snprintf(it->playlist, sizeof(it->playlist), "%.*s", (int)flen, rel);
    }
    // "Artista - Título.mp3" vira artista e título; senão, tudo é o título.
    const char *name = strrchr(rel, '/');
    name = name ? name + 1 : rel;
    char stem[LIB_NAME_MAX * 2];
    snprintf(stem, sizeof(stem), "%s", name);
    char *dot = strrchr(stem, '.');
    if (dot) {
        *dot = '\0';
    }
    char *sep = strstr(stem, " - ");
    if (sep) {
        *sep = '\0';
        copy_str(it->artist, sizeof(it->artist), stem);
        copy_str(it->title, sizeof(it->title), sep + 3);
    } else {
        copy_str(it->title, sizeof(it->title), stem);
    }
    char full[STORAGE_PATH_MAX];
    full_path(rel, full, sizeof(full));
    it->size_bytes = file_size(full);
    it->duration_ms = -1;
}

typedef struct {
    size_t start;
    size_t count;
    long *pos;  // posição da linha no índice, ou -1
} page_ctx_t;

static bool page_cb(lib_item_t *it, long pos, void *ctx)
{
    page_ctx_t *c = ctx;
    for (size_t i = 0; i < c->count; i++) {
        if (c->pos[i] < 0 && strcmp(rel_path(s_tracks[c->start + i]), it->path) == 0) {
            c->pos[i] = pos;
            break;
        }
    }
    return true;
}

lib_err_t lib_page(size_t start, size_t count, lib_item_cb cb, void *ctx)
{
    ensure_fresh();
    if (start >= s_count) {
        return LIB_OK;
    }
    if (count > s_count - start) {
        count = s_count - start;
    }
    page_ctx_t c = {.start = start, .count = count, .pos = malloc(count * sizeof(long))};
    lib_item_t *it = malloc(sizeof(lib_item_t));
    if (c.pos == NULL || it == NULL) {
        free(c.pos);
        free(it);
        return LIB_NO_MEMORY;
    }
    for (size_t i = 0; i < count; i++) {
        c.pos[i] = -1;
    }
    index_each(page_cb, &c);
    for (size_t i = 0; i < count; i++) {
        const char *rel = rel_path(s_tracks[start + i]);
        if (c.pos[i] < 0 || !read_index_at(c.pos[i], it)) {
            card_item(rel, it);
        }
        cb(it, ctx);
    }
    free(c.pos);
    free(it);
    return LIB_OK;
}

static void copy_item_cb(const lib_item_t *it, void *ctx)
{
    *(lib_item_t *)ctx = *it;
}

bool lib_get(size_t index, lib_item_t *out)
{
    ensure_fresh();
    if (index >= s_count) {
        return false;
    }
    return lib_page(index, 1, copy_item_cb, out) == LIB_OK;
}

bool lib_find(const char *item_id, lib_item_t *out)
{
    if (!lib_valid_id(item_id)) {
        return false;
    }
    if (index_find_id(item_id, out)) {
        char full[STORAGE_PATH_MAX];
        full_path(out->path, full, sizeof(full));
        return file_exists(full);
    }
    if (strncmp(item_id, "c-", 2) != 0) {
        return false;
    }
    ensure_fresh();
    for (size_t i = 0; i < s_count; i++) {
        card_item(rel_path(s_tracks[i]), out);
        if (strcmp(out->item_id, item_id) == 0) {
            return true;
        }
    }
    return false;
}

// Apaga a pasta da música se ela ficou vazia (nunca a raiz).
static void remove_empty_folder(const char *rel)
{
    size_t len = folder_len(rel);
    if (len == 0) {
        return;
    }
    char folder[STORAGE_PATH_MAX];
    snprintf(folder, sizeof(folder), "%s/%.*s", STORAGE_MOUNT_POINT, (int)len, rel);
    DIR *dir = opendir(folder);
    if (dir == NULL) {
        return;
    }
    bool empty = true;
    struct dirent *e;
    while ((e = readdir(dir)) != NULL) {
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
            empty = false;
            break;
        }
    }
    closedir(dir);
    if (empty) {
        rmdir(folder);
    }
}

lib_err_t lib_delete_item(const char *item_id)
{
    lib_item_t *it = malloc(sizeof(lib_item_t));
    if (it == NULL) {
        return LIB_NO_MEMORY;
    }
    lib_err_t err = LIB_OK;
    bool in_index = index_find_id(item_id, it);
    if (in_index || lib_find(item_id, it)) {
        char full[STORAGE_PATH_MAX];
        full_path(it->path, full, sizeof(full));
        if (unlink(full) != 0 && errno != ENOENT) {
            err = LIB_IO;
        } else {
            remove_empty_folder(it->path);
            if (in_index) {
                err = index_rewrite(drop_id, (void *)item_id, NULL);
            }
            s_dirty = true;
        }
    }
    free(it);
    return err;  // ID desconhecido: nada a fazer (idempotente)
}

// Apaga a pasta e tudo dentro (até 3 níveis, como a lista de músicas).
static bool remove_tree(char *path, size_t len, int depth)
{
    DIR *dir = opendir(path);
    if (dir == NULL) {
        return errno == ENOENT;
    }
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(dir)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
            continue;
        }
        size_t nlen = strlen(e->d_name);
        if (len + 1 + nlen + 1 > STORAGE_PATH_MAX) {
            ok = false;
            continue;
        }
        path[len] = '/';
        memcpy(path + len + 1, e->d_name, nlen + 1);
        struct stat st;
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
            ok = depth < 4 && remove_tree(path, len + 1 + nlen, depth + 1) && ok;
        } else if (unlink(path) != 0) {
            ok = false;
        }
        path[len] = '\0';
    }
    closedir(dir);
    return rmdir(path) == 0 && ok;
}

lib_err_t lib_delete_playlist(const char *name)
{
    if (name == NULL || name[0] == '\0' || name[0] == '.' || strchr(name, '/') || strchr(name, '\\')) {
        return LIB_BAD_REQUEST;
    }
    char *path = malloc(STORAGE_PATH_MAX);
    if (path == NULL) {
        return LIB_NO_MEMORY;
    }
    snprintf(path, STORAGE_PATH_MAX, "%s/%s", STORAGE_MOUNT_POINT, name);
    bool ok = remove_tree(path, strlen(path), 0);
    free(path);
    lib_err_t err = index_rewrite(drop_playlist, (void *)name, NULL);
    s_dirty = true;
    return ok ? err : LIB_IO;
}

lib_err_t lib_set_pinned(const char *item_id, bool pinned, lib_item_t *out)
{
    bool in_index = index_find_id(item_id, out);
    if (!in_index && !lib_find(item_id, out)) {
        return LIB_NOT_FOUND;
    }
    out->pinned = pinned;
    // MP3 copiado pelo computador entra no índice para guardar a marcação.
    return index_rewrite(in_index ? drop_id : NULL, (void *)item_id, out);
}

void lib_list_playlists(lib_playlist_cb cb, void *ctx)
{
    ensure_fresh();
    size_t i = 0;
    while (i < s_count) {
        const char *rel = rel_path(s_tracks[i]);
        size_t len = folder_len(rel);
        if (len == 0) {
            i++;
            continue;
        }
        char name[LIB_PLAYLIST_MAX];
        snprintf(name, sizeof(name), "%.*s", (int)len, rel);
        size_t items = 0;
        uint64_t bytes = 0;
        while (i < s_count) {
            const char *r = rel_path(s_tracks[i]);
            if (folder_len(r) != len || strncmp(r, rel, len) != 0) {
                break;
            }
            items++;
            bytes += file_size(s_tracks[i]);
            i++;
        }
        cb(name, items, bytes, ctx);
    }
}

// ---------------------------------------------------------------------------
// Envios
// ---------------------------------------------------------------------------

static void record_path(const char *upload_id, char *out, size_t size)
{
    snprintf(out, size, "%s/%s.rec", UP_DIR, upload_id);
}

static void part_path(const char *upload_id, char *out, size_t size)
{
    snprintf(out, size, "%s/%s.part", TMP_DIR, upload_id);
}

static bool load_record(const char *file, lib_upload_t *up)
{
    FILE *f = fopen(file, "r");
    if (f == NULL) {
        return false;
    }
    memset(up, 0, sizeof(*up));
    up->duration_ms = -1;
    char line[320];
    bool hash_ok = false;
    while (fgets(line, sizeof(line), f) != NULL) {
        char *eq = strchr(line, '=');
        if (eq == NULL) {
            continue;
        }
        *eq = '\0';
        char *v = eq + 1;
        char *nl = strpbrk(v, "\r\n");
        if (nl) {
            *nl = '\0';
        }
        if (strcmp(line, "upload_id") == 0) {
            snprintf(up->upload_id, sizeof(up->upload_id), "%s", v);
        } else if (strcmp(line, "item_id") == 0) {
            snprintf(up->item_id, sizeof(up->item_id), "%s", v);
        } else if (strcmp(line, "size") == 0) {
            up->size_bytes = strtoull(v, NULL, 10);
        } else if (strcmp(line, "offset") == 0) {
            up->offset = strtoull(v, NULL, 10);
        } else if (strcmp(line, "sha256") == 0) {
            snprintf(up->sha256, sizeof(up->sha256), "%s", v);
        } else if (strcmp(line, "seq") == 0) {
            up->seq = (uint32_t)strtoul(v, NULL, 10);
        } else if (strcmp(line, "hash") == 0) {
            hash_ok = sw_sha256_state_from_hex(&up->hash, v);
        } else if (strcmp(line, "playlist") == 0) {
            snprintf(up->playlist, sizeof(up->playlist), "%s", v);
        } else if (strcmp(line, "title") == 0) {
            snprintf(up->title, sizeof(up->title), "%s", v);
        } else if (strcmp(line, "artist") == 0) {
            snprintf(up->artist, sizeof(up->artist), "%s", v);
        } else if (strcmp(line, "source_id") == 0) {
            snprintf(up->source_id, sizeof(up->source_id), "%s", v);
        } else if (strcmp(line, "duration") == 0) {
            up->duration_ms = strtoll(v, NULL, 10);
        } else if (strcmp(line, "pinned") == 0) {
            up->pinned = atoi(v) != 0;
        }
    }
    fclose(f);
    if (!hash_ok) {
        // Sem o estado do hash, o envio recomeça do zero.
        sw_sha256_init(&up->hash);
        up->offset = 0;
    }
    return up->upload_id[0] != '\0' && up->item_id[0] != '\0';
}

lib_err_t lib_upload_save(const lib_upload_t *up)
{
    char file[96], tmp[96];
    record_path(up->upload_id, file, sizeof(file));
    snprintf(tmp, sizeof(tmp), "%s/%s.new", UP_DIR, up->upload_id);
    FILE *f = fopen(tmp, "w");
    if (f == NULL) {
        return LIB_IO;
    }
    char hash[SHA256_STATE_HEX_LEN + 1];
    sw_sha256_state_to_hex(&up->hash, hash);
    char playlist[LIB_PLAYLIST_MAX], title[LIB_NAME_MAX], artist[LIB_NAME_MAX], source[LIB_SOURCE_MAX];
    clean_field(up->playlist, playlist, sizeof(playlist));
    clean_field(up->title, title, sizeof(title));
    clean_field(up->artist, artist, sizeof(artist));
    clean_field(up->source_id, source, sizeof(source));
    fprintf(f,
            "upload_id=%s\nitem_id=%s\nsize=%llu\noffset=%llu\nsha256=%s\nseq=%lu\nhash=%s\n"
            "playlist=%s\ntitle=%s\nartist=%s\nsource_id=%s\nduration=%lld\npinned=%d\n",
            up->upload_id, up->item_id, (unsigned long long)up->size_bytes, (unsigned long long)up->offset,
            up->sha256, (unsigned long)up->seq, hash, playlist, title, artist, source, (long long)up->duration_ms,
            up->pinned ? 1 : 0);
    bool ok = fflush(f) == 0 && fsync(fileno(f)) == 0;
    fclose(f);
    if (!ok) {
        unlink(tmp);
        return LIB_IO;
    }
    unlink(file);
    return rename(tmp, file) == 0 ? LIB_OK : LIB_IO;
}

typedef bool (*upload_each_cb)(const lib_upload_t *up, void *ctx);

static void uploads_each(upload_each_cb cb, void *ctx)
{
    DIR *dir = opendir(UP_DIR);
    if (dir == NULL) {
        return;
    }
    lib_upload_t *up = malloc(sizeof(lib_upload_t));
    struct dirent *e;
    while (up != NULL && (e = readdir(dir)) != NULL) {
        size_t len = strlen(e->d_name);
        char file[96];
        if (len < 5 || strcmp(e->d_name + len - 4, ".rec") != 0 || len > 40) {
            continue;
        }
        join(file, sizeof(file), UP_DIR, "/", e->d_name, NULL);
        if (load_record(file, up) && !cb(up, ctx)) {
            break;
        }
    }
    free(up);
    closedir(dir);
}

bool lib_upload_find(const char *upload_id, lib_upload_t *out)
{
    if (upload_id == NULL || strlen(upload_id) >= LIB_UPLOAD_ID_MAX || !lib_valid_id(upload_id)) {
        return false;
    }
    char file[96];
    record_path(upload_id, file, sizeof(file));
    return load_record(file, out) && strcmp(out->upload_id, upload_id) == 0;
}

typedef struct {
    const char *item_id;
    const char *sha;
    lib_upload_t *out;
    bool found;
} find_up_ctx_t;

static bool find_up_cb(const lib_upload_t *up, void *ctx)
{
    find_up_ctx_t *c = ctx;
    if (strcmp(up->item_id, c->item_id) == 0 && strcmp(up->sha256, c->sha) == 0) {
        *c->out = *up;
        c->found = true;
        return false;
    }
    return true;
}

bool lib_upload_find_item(const char *item_id, const char *sha256_hex, lib_upload_t *out)
{
    find_up_ctx_t c = {.item_id = item_id, .sha = sha256_hex, .out = out};
    uploads_each(find_up_cb, &c);
    return c.found;
}

lib_err_t lib_upload_delete(const char *upload_id)
{
    char file[96];
    record_path(upload_id, file, sizeof(file));
    unlink(file);
    part_path(upload_id, file, sizeof(file));
    unlink(file);
    return LIB_OK;
}

typedef struct {
    size_t count;
    uint32_t max_seq;
    uint32_t min_seq;
    char oldest[LIB_UPLOAD_ID_MAX];
    uint64_t reserved;
} up_stats_t;

static bool stats_cb(const lib_upload_t *up, void *ctx)
{
    up_stats_t *s = ctx;
    if (s->count == 0 || up->seq < s->min_seq) {
        s->min_seq = up->seq;
        snprintf(s->oldest, sizeof(s->oldest), "%s", up->upload_id);
    }
    if (up->seq > s->max_seq) {
        s->max_seq = up->seq;
    }
    s->count++;
    s->reserved += up->size_bytes > up->offset ? up->size_bytes - up->offset : 0;
    return true;
}

uint64_t lib_reserved_bytes(void)
{
    up_stats_t s = {0};
    uploads_each(stats_cb, &s);
    return s.reserved;
}

typedef struct {
    lib_upload_cb cb;
    void *ctx;
} list_up_ctx_t;

static bool list_up_cb(const lib_upload_t *up, void *ctx)
{
    list_up_ctx_t *c = ctx;
    c->cb(up, c->ctx);
    return true;
}

void lib_list_uploads(lib_upload_cb cb, void *ctx)
{
    list_up_ctx_t c = {.cb = cb, .ctx = ctx};
    uploads_each(list_up_cb, &c);
}

lib_err_t lib_upload_create(lib_upload_t *up)
{
    up_stats_t s = {0};
    uploads_each(stats_cb, &s);
    if (s.count >= LIB_MAX_UPLOADS) {
        lib_upload_delete(s.oldest);  // o envio parado há mais tempo dá lugar
    }
    uint8_t rnd[6];
    lib_random(rnd, sizeof(rnd));
    char hex[13];
    sw_sha256_to_hex(rnd, sizeof(rnd), hex);
    snprintf(up->upload_id, sizeof(up->upload_id), "u-%s", hex);
    up->seq = s.max_seq + 1;
    up->offset = 0;
    sw_sha256_init(&up->hash);
    char part[96];
    part_path(up->upload_id, part, sizeof(part));
    FILE *f = fopen(part, "w");
    if (f == NULL) {
        return LIB_IO;
    }
    fclose(f);
    return lib_upload_save(up);
}

int lib_upload_write_begin(lib_upload_t *up)
{
    char part[96];
    part_path(up->upload_id, part, sizeof(part));
    int fd = open(part, O_WRONLY | O_CREAT, 0664);
    if (fd < 0) {
        return -1;
    }
    // Bytes depois do offset salvo (de uma queda antes de salvar o registro)
    // são descartados: o app manda de novo a partir do offset.
    if (ftruncate(fd, (off_t)up->offset) != 0 || lseek(fd, (off_t)up->offset, SEEK_SET) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

lib_err_t lib_upload_write_data(int fd, lib_upload_t *up, const void *data, size_t len)
{
    const uint8_t *p = data;
    size_t left = len;
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n <= 0) {
            return LIB_IO;
        }
        sw_sha256_update(&up->hash, p, (size_t)n);
        up->offset += (uint64_t)n;
        p += n;
        left -= (size_t)n;
    }
    return LIB_OK;
}

lib_err_t lib_upload_write_end(int fd, lib_upload_t *up)
{
    bool ok = fsync(fd) == 0;
    ok = close(fd) == 0 && ok;
    lib_err_t err = lib_upload_save(up);
    return ok ? err : LIB_IO;
}

lib_err_t lib_upload_complete(const lib_upload_t *up, lib_item_t *out)
{
    if (up->offset != up->size_bytes) {
        return LIB_INCOMPLETE;
    }
    sha256_ctx_t ctx = up->hash;
    uint8_t digest[SHA256_BYTES];
    sw_sha256_final(&ctx, digest);
    char hex[SHA256_HEX_LEN + 1];
    sw_sha256_to_hex(digest, SHA256_BYTES, hex);
    if (strcmp(hex, up->sha256) != 0) {
        lib_upload_delete(up->upload_id);
        return LIB_HASH_MISMATCH;
    }

    char folder[LIB_PLAYLIST_MAX];
    lib_safe_name(up->playlist, "", FOLDER_LIMIT, folder, sizeof(folder));
    char base_in[LIB_NAME_MAX * 2 + 4];
    const char *title = up->title[0] ? up->title : "Sem título";
    if (up->artist[0]) {
        snprintf(base_in, sizeof(base_in), "%s - %s", up->artist, title);
    } else {
        snprintf(base_in, sizeof(base_in), "%s", title);
    }
    char base[FILE_LIMIT + 8];
    lib_safe_name(base_in, up->item_id, FILE_LIMIT, base, sizeof(base));

    char dir[STORAGE_PATH_MAX];
    if (folder[0]) {
        snprintf(dir, sizeof(dir), "%s/%s", STORAGE_MOUNT_POINT, folder);
        mkdir(dir, 0775);
    } else {
        snprintf(dir, sizeof(dir), "%s", STORAGE_MOUNT_POINT);
    }

    // O mesmo item_id já no cartão (com outro conteúdo): o arquivo é trocado.
    lib_item_t *old = malloc(sizeof(lib_item_t));
    if (old == NULL) {
        return LIB_NO_MEMORY;
    }
    bool replace = index_find_id(up->item_id, old);
    if (replace) {
        char old_full[STORAGE_PATH_MAX];
        full_path(old->path, old_full, sizeof(old_full));
        unlink(old_full);
    }
    free(old);

    char target[STORAGE_PATH_MAX];
    join(target, sizeof(target), dir, "/", base, ".mp3");
    for (int n = 2; file_exists(target) && n < 1000; n++) {
        char suffix[24];
        snprintf(suffix, sizeof(suffix), " (%d).mp3", n);
        join(target, sizeof(target), dir, "/", base, suffix);
    }
    char part[96];
    part_path(up->upload_id, part, sizeof(part));
    if (rename(part, target) != 0) {
        return LIB_IO;
    }

    memset(out, 0, sizeof(*out));
    snprintf(out->item_id, sizeof(out->item_id), "%s", up->item_id);
    snprintf(out->path, sizeof(out->path), "%s", rel_path(target));
    snprintf(out->playlist, sizeof(out->playlist), "%s", folder);
    snprintf(out->title, sizeof(out->title), "%s", title);
    snprintf(out->artist, sizeof(out->artist), "%s", up->artist);
    out->size_bytes = up->size_bytes;
    snprintf(out->sha256, sizeof(out->sha256), "%s", up->sha256);
    out->from_app = true;
    out->pinned = up->pinned;
    out->duration_ms = up->duration_ms;
    snprintf(out->source_id, sizeof(out->source_id), "%s", up->source_id);

    lib_err_t err = index_rewrite(replace ? drop_id : NULL, (void *)up->item_id, out);
    char rec[96];
    record_path(up->upload_id, rec, sizeof(rec));
    unlink(rec);
    s_dirty = true;
    return err;
}

int64_t lib_applied_version(void)
{
    FILE *f = fopen(STATE_FILE, "r");
    long long v = 0;
    if (f) {
        if (fscanf(f, "applied_version=%lld", &v) != 1) {
            v = 0;
        }
        fclose(f);
    }
    return v;
}

lib_err_t lib_set_applied_version(int64_t version)
{
    FILE *f = fopen(STATE_FILE, "w");
    if (f == NULL) {
        return LIB_IO;
    }
    fprintf(f, "applied_version=%lld\n", (long long)version);
    bool ok = fflush(f) == 0 && fsync(fileno(f)) == 0;
    fclose(f);
    return ok ? LIB_OK : LIB_IO;
}
