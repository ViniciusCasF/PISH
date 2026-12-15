// Cartão microSD (Parte 2).
//
// Monta o cartão por SPI (VSPI) em FAT32 e lista as músicas. Os arquivos
// ficam em STORAGE_MOUNT_POINT e são lidos com as funções comuns de arquivo
// (open, read, fopen...).
//
// Uso:
//   1. storage_mount() monta o cartão. Sem cartão, devolve erro.
//   2. storage_find_tracks() lista os MP3, em ordem natural (2 antes de 10).
//   3. storage_unmount() antes de tirar o cartão.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef STORAGE_MOUNT_POINT
#define STORAGE_MOUNT_POINT "/sdcard"
#endif
#define STORAGE_MAX_TRACKS  200   // músicas listadas por vez
#define STORAGE_PATH_MAX    300   // caminho completo, com o '\0'

// Monta o cartão. Não formata: um cartão ilegível só gera erro.
esp_err_t storage_mount(void);

// Desmonta e libera o barramento SPI.
esp_err_t storage_unmount(void);

bool storage_is_mounted(void);

// Pergunta ao cartão se ele ainda responde (false se foi removido).
bool storage_card_ok(void);

// Espaço total e livre, em bytes.
esp_err_t storage_get_space(uint64_t *total, uint64_t *free_bytes);

// Mostra no terminal o modelo, o tipo, o tamanho e a velocidade do cartão.
void storage_print_card_info(void);

// Lista os arquivos .mp3 do cartão, incluindo as pastas (até 3 níveis), em
// ordem natural. Devolve uma lista alocada: libere com storage_free_tracks().
esp_err_t storage_find_tracks(char ***paths, size_t *count);
void storage_free_tracks(char **paths, size_t count);

// Lê o arquivo do começo ao fim (até 8 MB) e mede a velocidade de leitura.
esp_err_t storage_read_speed(const char *path, uint32_t *kbytes_per_s, uint32_t *bytes_read);

// Monta o caminho completo: "1.mp3" vira "/sdcard/1.mp3".
void storage_full_path(const char *name, char *out, size_t size);

// Registra os comandos de teste: sd_mount, sd_unmount, sd_info, sd_ls e sd_speed.
esp_err_t storage_register_commands(void);

#ifdef __cplusplus
}
#endif
