// Comandos de teste do modo de download (Parte 4).
//
//   wifi_set <rede> [senha]   salva o Wi-Fi (use aspas se o nome tiver espaço)
//   wifi_info                 mostra a rede salva
//   dl_start                  liga o modo de download (mostra o IP e o código)
//   dl_stop                   desliga
//   dl_status                 estado, músicas recebidas, velocidade e memória
//   dl_bench [MB]             mede a gravação no cartão do jeito que o envio grava

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "dev_console.h"
#include "library.h"
#include "storage.h"
#include "transfer.h"
#include "wifi_link.h"

static int cmd_wifi_set(int argc, char **argv)
{
    if (argc < 2) {
        printf("Uso: wifi_set <rede> [senha]   (use aspas se tiver espaço: wifi_set \"Minha Casa\" senha123)\n");
        return 1;
    }
    esp_err_t err = wifi_link_save(argv[1], argc > 2 ? argv[2] : "");
    if (err != ESP_OK) {
        printf("Não salvou: %s (rede até 32 caracteres, senha até 64)\n", esp_err_to_name(err));
        return 1;
    }
    printf("Wi-Fi salvo: \"%s\". Para testar: dl_start\n", argv[1]);
    return 0;
}

static int cmd_wifi_info(int argc, char **argv)
{
    char ssid[WIFI_SSID_MAX];
    char pass[WIFI_PASS_MAX];
    if (!wifi_link_saved(ssid, sizeof(ssid), pass, sizeof(pass))) {
        printf("Nenhum Wi-Fi salvo. Use: wifi_set <rede> [senha]\n");
        return 1;
    }
    printf("Rede salva: \"%s\" (%s senha)\n", ssid, pass[0] ? "com" : "sem");
    return 0;
}

static int cmd_dl_start(int argc, char **argv)
{
    if (transfer_start() != ESP_OK) {
        printf("Não ligou o modo de download.\n");
        return 1;
    }
    printf("Ligando o Wi-Fi... o endereço e o código aparecem em seguida (ou veja dl_status).\n");
    return 0;
}

static int cmd_dl_stop(int argc, char **argv)
{
    transfer_stop();
    printf("Encerrando o modo de download.\n");
    return 0;
}

static const char *state_name(transfer_state_t s)
{
    switch (s) {
    case TRANSFER_OFF: return "desligado";
    case TRANSFER_CONNECTING: return "conectando ao Wi-Fi";
    case TRANSFER_WAITING: return "esperando o app";
    case TRANSFER_SESSION: return "app conectado";
    case TRANSFER_STOPPING: return "encerrando";
    case TRANSFER_ERROR: return "erro";
    }
    return "?";
}

static int cmd_dl_status(int argc, char **argv)
{
    transfer_status_t st;
    transfer_get_status(&st);
    printf("Modo de download: %s%s%s\n", state_name(st.state), st.message[0] ? " - " : "", st.message);
    if (st.ip[0]) {
        printf("  Endereço: %s:%u  código: %s  sinal: %d dBm\n", st.ip, st.port, st.code, st.rssi);
        printf("  Recebidas: %lu  removidas: %lu  dados: %lu KB  gravação: %lu KB/s\n",
               (unsigned long)st.received, (unsigned long)st.removed, (unsigned long)(st.bytes / 1024),
               (unsigned long)st.kbps);
        if (st.current[0]) {
            printf("  Chegando: %s (%u%%)\n", st.current, st.percent);
        }
        printf("  Sem pedidos do app há %lu s (encerra com 600 s)\n", (unsigned long)st.idle_s);
    }
    printf("  Memória livre: %lu KB (mínima no modo: %lu KB, desde que ligou: %lu KB, maior bloco: %lu KB)\n",
           (unsigned long)(esp_get_free_heap_size() / 1024), (unsigned long)(st.heap_min / 1024),
           (unsigned long)(esp_get_minimum_free_heap_size() / 1024),
           (unsigned long)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
    return 0;
}

// Grava um arquivo de teste pelo mesmo caminho do envio (pedaços de 8 KB,
// SHA-256 e fsync a cada 256 KB) e mede a velocidade. É o limite do lado da
// pulseira: com o Wi-Fi, o envio não passa disso.
static int cmd_dl_bench(int argc, char **argv)
{
    int mb = argc > 1 ? atoi(argv[1]) : 4;
    if (mb < 1 || mb > 64) {
        printf("Uso: dl_bench [MB] (1 a 64; padrão 4)\n");
        return 1;
    }
    if (transfer_active()) {
        printf("Desligue o modo de download antes (dl_stop).\n");
        return 1;
    }
    if (!storage_is_mounted() && storage_mount() != ESP_OK) {
        printf("Sem cartão.\n");
        return 1;
    }
    if (lib_init() != LIB_OK) {
        printf("Erro ao preparar o cartão.\n");
        return 1;
    }
    uint8_t *buf = malloc(8 * 1024);
    lib_upload_t *up = calloc(1, sizeof(lib_upload_t));
    if (buf == NULL || up == NULL) {
        free(buf);
        free(up);
        printf("Sem memória.\n");
        return 1;
    }
    for (size_t i = 0; i < 8 * 1024; i++) {
        buf[i] = (uint8_t)(i * 31);
    }
    snprintf(up->item_id, sizeof(up->item_id), "bench");
    up->size_bytes = (uint64_t)mb * 1024 * 1024;
    memset(up->sha256, '0', SHA256_HEX_LEN);
    if (lib_upload_create(up) != LIB_OK) {
        printf("Não criou o arquivo de teste.\n");
        free(buf);
        free(up);
        return 1;
    }
    printf("Gravando %d MB no cartão...\n", mb);
    fflush(stdout);
    int64_t t0 = esp_timer_get_time();
    bool ok = true;
    while (ok && up->offset < up->size_bytes) {
        int fd = lib_upload_write_begin(up);
        if (fd < 0) {
            ok = false;
            break;
        }
        for (int i = 0; i < 32 && up->offset < up->size_bytes; i++) {  // 32 x 8 KB = um bloco de 256 KB
            if (lib_upload_write_data(fd, up, buf, 8 * 1024) != LIB_OK) {
                ok = false;
                break;
            }
        }
        ok = lib_upload_write_end(fd, up) == LIB_OK && ok;
    }
    int64_t us = esp_timer_get_time() - t0;
    lib_upload_delete(up->upload_id);
    if (ok && us > 0) {
        uint32_t kbps = (uint32_t)(up->size_bytes * 1000000 / (uint64_t)us / 1024);
        unsigned long tenths = (unsigned long)(us / 100000);
        unsigned long song = kbps ? 5UL * 1024 * 10 / kbps : 0;  // décimos de segundo
        printf("Gravou %d MB em %lu,%lu s: %lu KB/s.\n", mb, tenths / 10, tenths % 10, (unsigned long)kbps);
        printf("Uma música de 5 MB levaria uns %lu,%lu s só para gravar.\n", song / 10, song % 10);
    } else {
        printf("Erro ao gravar no cartão.\n");
    }
    free(buf);
    free(up);
    return ok ? 0 : 1;
}

esp_err_t transfer_register_commands(void)
{
    const esp_console_cmd_t cmds[] = {
        {.command = "wifi_set", .help = "Salva o Wi-Fi: wifi_set <rede> [senha]", .func = cmd_wifi_set},
        {.command = "wifi_info", .help = "Mostra o Wi-Fi salvo", .func = cmd_wifi_info},
        {.command = "dl_start", .help = "Liga o modo de download (envio de músicas pelo Wi-Fi)", .func = cmd_dl_start},
        {.command = "dl_stop", .help = "Desliga o modo de download", .func = cmd_dl_stop},
        {.command = "dl_status", .help = "Estado do modo de download, velocidade e memória", .func = cmd_dl_status},
        {.command = "dl_bench", .help = "Mede a gravação no cartão: dl_bench [MB]", .func = cmd_dl_bench},
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        esp_err_t err = dev_console_register(&cmds[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
