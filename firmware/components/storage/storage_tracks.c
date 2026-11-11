// Lista das músicas do cartão (Parte 2). Só usa as funções comuns de
// arquivo, sem nada do ESP-IDF, então também roda nos testes do computador.

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "storage.h"

#define MAX_DEPTH 3  // pastas dentro de pastas

typedef struct {
    char **paths;
    size_t count;
    bool truncated;
} track_list_t;

// Ordem natural, sem diferenciar maiúsculas: "2.mp3" vem antes de "10.mp3".
static int natural_cmp(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            while (*a == '0') {
                a++;
            }
            while (*b == '0') {
                b++;
            }
            size_t la = 0;
            size_t lb = 0;
            while (isdigit((unsigned char)a[la])) {
                la++;
            }
            while (isdigit((unsigned char)b[lb])) {
                lb++;
            }
            if (la != lb) {
                return la < lb ? -1 : 1;  // o número com mais dígitos é maior
            }
            int c = strncmp(a, b, la);
            if (c != 0) {
                return c;
            }
            a += la;
            b += lb;
        } else {
            int ca = tolower((unsigned char)*a);
            int cb = tolower((unsigned char)*b);
            if (ca != cb) {
                return ca < cb ? -1 : 1;
            }
            a++;
            b++;
        }
    }
    return (unsigned char)*a - (unsigned char)*b;
}

static int path_cmp(const void *pa, const void *pb)
{
    return natural_cmp(*(const char *const *)pa, *(const char *const *)pb);
}

static bool is_mp3(const char *name)
{
    size_t len = strlen(name);
    return len > 4 && strcasecmp(name + len - 4, ".mp3") == 0;
}

static bool skip_entry(const char *name)
{
    // Pastas e arquivos ocultos, e a pasta de sistema que o Windows cria.
    return name[0] == '.' || strcasecmp(name, "System Volume Information") == 0;
}

static void scan_dir(char *path, size_t len, int depth, track_list_t *list)
{
    DIR *dir = opendir(path);
    if (dir == NULL) {
        return;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && !list->truncated) {
        if (skip_entry(entry->d_name)) {
            continue;
        }
        size_t name_len = strlen(entry->d_name);
        if (len + 1 + name_len + 1 > STORAGE_PATH_MAX) {
            continue;  // caminho longo demais
        }
        path[len] = '/';
        memcpy(path + len + 1, entry->d_name, name_len + 1);

        bool is_dir = entry->d_type == DT_DIR;
        bool is_file = entry->d_type == DT_REG;
        if (entry->d_type == DT_UNKNOWN) {
            struct stat st;
            if (stat(path, &st) == 0) {
                is_dir = S_ISDIR(st.st_mode);
                is_file = S_ISREG(st.st_mode);
            }
        }

        if (is_dir && depth < MAX_DEPTH) {
            scan_dir(path, len + 1 + name_len, depth + 1, list);
        } else if (is_file && is_mp3(entry->d_name)) {
            if (list->count == STORAGE_MAX_TRACKS) {
                list->truncated = true;
            } else {
                char *copy = strdup(path);
                if (copy != NULL) {
                    list->paths[list->count++] = copy;
                }
            }
        }
        path[len] = '\0';
    }
    closedir(dir);
}

esp_err_t storage_find_tracks(char ***paths, size_t *count)
{
    if (paths == NULL || count == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *paths = NULL;
    *count = 0;

    track_list_t list = {.paths = calloc(STORAGE_MAX_TRACKS, sizeof(char *))};
    char *path = malloc(STORAGE_PATH_MAX);
    if (list.paths == NULL || path == NULL) {
        free(list.paths);
        free(path);
        return ESP_ERR_NO_MEM;
    }
    strcpy(path, STORAGE_MOUNT_POINT);
    scan_dir(path, strlen(path), 0, &list);
    free(path);

    if (list.truncated) {
        printf("Aviso: o cartão tem mais de %d músicas; só as primeiras foram listadas.\n",
               STORAGE_MAX_TRACKS);
    }
    qsort(list.paths, list.count, sizeof(char *), path_cmp);

    // Devolve só o espaço usado.
    if (list.count == 0) {
        free(list.paths);
        list.paths = NULL;
    } else {
        char **shrunk = realloc(list.paths, list.count * sizeof(char *));
        if (shrunk != NULL) {
            list.paths = shrunk;
        }
    }
    *paths = list.paths;
    *count = list.count;
    return ESP_OK;
}

void storage_free_tracks(char **paths, size_t count)
{
    if (paths == NULL) {
        return;
    }
    for (size_t i = 0; i < count; i++) {
        free(paths[i]);
    }
    free(paths);
}

void storage_full_path(const char *name, char *out, size_t size)
{
    if (name[0] == '/') {
        snprintf(out, size, "%s", name);
    } else {
        snprintf(out, size, "%s/%s", STORAGE_MOUNT_POINT, name);
    }
}
