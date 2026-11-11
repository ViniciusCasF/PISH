// Comandos de teste do cartão (Parte 2, subparte 2.1).
//
//   sd_mount              monta o cartão
//   sd_unmount            desmonta (antes de tirar o cartão)
//   sd_info               modelo, tamanho e espaço livre
//   sd_ls [pasta]         lista os arquivos
//   sd_speed <arquivo>    mede a velocidade de leitura

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "dev_console.h"
#include "storage.h"

static int cmd_sd_mount(int argc, char **argv)
{
    esp_err_t err = storage_mount();
    if (err != ESP_OK) {
        printf("Não montou: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("Cartão montado. Para atualizar a lista de músicas: rescan\n");
    return 0;
}

static int cmd_sd_unmount(int argc, char **argv)
{
    storage_unmount();
    printf("Pode tirar o cartão.\n");
    return 0;
}

static int cmd_sd_info(int argc, char **argv)
{
    if (!storage_is_mounted()) {
        printf("Cartão não montado. Use sd_mount.\n");
        return 1;
    }
    storage_print_card_info();
    uint64_t total = 0;
    uint64_t free_bytes = 0;
    if (storage_get_space(&total, &free_bytes) == ESP_OK) {
        printf("Espaço: %lu MB, %lu MB livres\n", (unsigned long)(total / (1024 * 1024)),
               (unsigned long)(free_bytes / (1024 * 1024)));
    }
    return 0;
}

static int cmd_sd_ls(int argc, char **argv)
{
    if (!storage_is_mounted()) {
        printf("Cartão não montado. Use sd_mount.\n");
        return 1;
    }
    char path[STORAGE_PATH_MAX];
    storage_full_path(argc > 1 ? argv[1] : "", path, sizeof(path));
    size_t len = strlen(path);
    if (len > 1 && path[len - 1] == '/') {
        path[len - 1] = '\0';  // "/sdcard/" vira "/sdcard"
    }

    DIR *dir = opendir(path);
    if (dir == NULL) {
        printf("Pasta não encontrada: %s\n", path);
        return 1;
    }
    unsigned files = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        char full[STORAGE_PATH_MAX];
        int n = snprintf(full, sizeof(full), "%s/%s", path, entry->d_name);
        struct stat st;
        if (n > 0 && (size_t)n < sizeof(full) && stat(full, &st) == 0 && S_ISDIR(st.st_mode)) {
            printf("  %-40s  pasta\n", entry->d_name);
        } else if (n > 0 && (size_t)n < sizeof(full) && stat(full, &st) == 0) {
            printf("  %-40s  %8lu KB\n", entry->d_name, (unsigned long)(st.st_size / 1024));
        } else {
            printf("  %s\n", entry->d_name);
        }
        files++;
    }
    closedir(dir);
    printf("%u itens em %s\n", files, path);
    return 0;
}

static int cmd_sd_speed(int argc, char **argv)
{
    if (argc != 2) {
        printf("Uso: sd_speed <arquivo>   (ex.: sd_speed 1.mp3; nome com espaço vai entre aspas)\n");
        return 1;
    }
    char path[STORAGE_PATH_MAX];
    storage_full_path(argv[1], path, sizeof(path));

    printf("Lendo %s...\n", path);
    uint32_t kbps = 0;
    uint32_t bytes = 0;
    esp_err_t err = storage_read_speed(path, &kbps, &bytes);
    if (err == ESP_ERR_INVALID_STATE) {
        printf("Cartão não montado. Use sd_mount.\n");
        return 1;
    }
    if (err == ESP_ERR_NOT_FOUND) {
        printf("Arquivo não encontrado. Veja os nomes com sd_ls.\n");
        return 1;
    }
    if (err != ESP_OK) {
        printf("Erro de leitura depois de %lu KB: %s\n", (unsigned long)(bytes / 1024),
               esp_err_to_name(err));
        return 1;
    }
    // MP3 de 320 kbps precisa de 40 KB/s.
    printf("Leu %lu KB a %lu KB/s (%lu vezes o necessário para um MP3 de 320 kbps).\n",
           (unsigned long)(bytes / 1024), (unsigned long)kbps, (unsigned long)(kbps / 40));
    return 0;
}

esp_err_t storage_register_commands(void)
{
    static const esp_console_cmd_t commands[] = {
        {.command = "sd_mount", .help = "Monta o cartão microSD", .func = &cmd_sd_mount},
        {.command = "sd_unmount", .help = "Desmonta o cartão (antes de tirá-lo)", .func = &cmd_sd_unmount},
        {.command = "sd_info", .help = "Mostra o modelo, o tamanho e o espaço livre do cartão",
         .func = &cmd_sd_info},
        {.command = "sd_ls", .hint = "[pasta]", .help = "Lista os arquivos do cartão",
         .func = &cmd_sd_ls},
        {.command = "sd_speed", .hint = "<arquivo>",
         .help = "Lê um arquivo inteiro e mede a velocidade do cartão", .func = &cmd_sd_speed},
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        esp_err_t err = dev_console_register(&commands[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
