// Modo de download (Parte 4). Ver transfer.h.
//
// Uma tarefa própria liga e desliga o modo: assim o botão de voltar e o
// pedido do app (que chega dentro do servidor HTTP) não precisam esperar o
// Wi-Fi conectar ou desligar.

#include "transfer.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "library.h"
#include "player.h"
#include "session.h"
#include "storage.h"
#include "transfer_priv.h"
#include "wifi_link.h"

static const char *TAG = "transfer";

#define TASK_STACK        6144
#define TASK_PRIORITY     4
#define CONNECT_TIMEOUT   30000           // ms para conectar ao Wi-Fi
#define IDLE_STOP_MS      (10 * 60 * 1000)  // sem pedido do app: encerra (4.6)
#define LOST_WIFI_MS      60000           // Wi-Fi caiu e não voltou: encerra

typedef enum {
    CMD_START,
    CMD_STOP,
} cmd_t;

static QueueHandle_t s_cmds;
static SemaphoreHandle_t s_lock;
static transfer_status_t s_status;
static uint64_t s_last_activity;
static uint64_t s_write_ms;
static bool s_changed;
static char s_device_id[8];

// ---------------------------------------------------------------------------
// Ligações usadas pelo api.c (transfer_priv.h)
// ---------------------------------------------------------------------------

void lib_random(void *buf, size_t len)
{
    esp_fill_random(buf, len);
}

uint64_t transfer_now_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000);
}

void transfer_note_activity(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_last_activity = transfer_now_ms();
    xSemaphoreGive(s_lock);
}

void transfer_note_progress(const char *title, uint64_t offset, uint64_t size, uint32_t bytes, uint32_t ms)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(s_status.current, sizeof(s_status.current), "%s", title);
    s_status.percent = size > 0 ? (uint8_t)(offset * 100 / size) : 0;
    s_status.bytes += bytes;
    s_write_ms += ms;
    s_status.kbps = s_write_ms > 0 ? (uint32_t)(s_status.bytes / s_write_ms * 1000 / 1024) : 0;
    s_last_activity = transfer_now_ms();
    xSemaphoreGive(s_lock);
}

void transfer_note_changed(bool added)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (added) {
        s_status.received++;
        s_status.current[0] = '\0';
    } else {
        s_status.removed++;
    }
    s_changed = true;
    xSemaphoreGive(s_lock);
}

void transfer_request_stop(void)
{
    cmd_t cmd = CMD_STOP;
    xQueueSend(s_cmds, &cmd, 0);
}

void transfer_set_clock(const char *iso_utc)
{
    struct tm tm = {0};
    if (sscanf(iso_utc, "%d-%d-%dT%d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min,
               &tm.tm_sec) != 6) {
        return;
    }
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    time_t t = mktime(&tm);  // o fuso do ESP32 é UTC
    if (t > 0) {
        struct timeval tv = {.tv_sec = t};
        settimeofday(&tv, NULL);
    }
}

void transfer_space(uint64_t *total, uint64_t *free_bytes)
{
    if (storage_get_space(total, free_bytes) != ESP_OK) {
        *total = 0;
        *free_bytes = 0;
    }
}

const char *transfer_firmware_version(void)
{
    return esp_app_get_description()->version;
}

const char *transfer_device_id(void)
{
    return s_device_id;
}

// ---------------------------------------------------------------------------
// Modo de download
// ---------------------------------------------------------------------------

static void set_state(transfer_state_t state, const char *message)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_status.state = state;
    snprintf(s_status.message, sizeof(s_status.message), "%s", message ? message : "");
    xSemaphoreGive(s_lock);
}

static void fail(const char *message)
{
    ESP_LOGE(TAG, "%s", message);
    player_wake();  // se o player liberou a memória, volta
    set_state(TRANSFER_ERROR, message);
}

static void do_start(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memset(&s_status, 0, sizeof(s_status));
    s_status.state = TRANSFER_CONNECTING;
    s_status.port = TRANSFER_PORT;
    s_status.heap_min = esp_get_free_heap_size();
    s_write_ms = 0;
    s_changed = false;
    xSemaphoreGive(s_lock);

    if (!storage_is_mounted() && storage_mount() != ESP_OK) {
        fail("Sem cartão de memória");
        return;
    }
    if (!wifi_link_saved((char[WIFI_SSID_MAX]){0}, WIFI_SSID_MAX, NULL, 0)) {
        fail("Nenhum Wi-Fi salvo (comando wifi_set)");
        return;
    }
    // No protótipo, a música para durante o envio (4.8 fica para depois), e o
    // player libera a memória dele (uns 48 KB): sem isso, o Wi-Fi e o servidor
    // HTTP não cabem com o Bluetooth ligado (teste na placa de 14/12/2026).
    esp_err_t perr = player_sleep();
    if (perr != ESP_OK) {
        ESP_LOGW(TAG, "O player não liberou a memória: %s", esp_err_to_name(perr));
    }
    if (lib_init() != LIB_OK) {
        fail("Erro ao preparar o cartão");
        return;
    }
    lib_refresh();

    char code[8];
    snprintf(code, sizeof(code), "%06lu", (unsigned long)(esp_random() % 1000000));
    session_reset(code);

    char ip[16] = "";
    esp_err_t err = wifi_link_start(CONNECT_TIMEOUT, ip);
    if (err != ESP_OK) {
        lib_release();
        fail("Não conectou ao Wi-Fi");
        return;
    }
    err = api_start(TRANSFER_PORT);
    if (err != ESP_OK) {
        // Diagnóstico: o motivo mais provável é falta de memória (Wi-Fi + Bluetooth juntos).
        ESP_LOGE(TAG, "api_start falhou: %s. Memória livre %lu KB, maior bloco %lu KB.", esp_err_to_name(err),
                 (unsigned long)(esp_get_free_heap_size() / 1024),
                 (unsigned long)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
        wifi_link_stop();
        lib_release();
        fail("Não abriu a porta da API");
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(s_status.ip, sizeof(s_status.ip), "%s", ip);
    snprintf(s_status.code, sizeof(s_status.code), "%s", code);
    s_status.state = TRANSFER_WAITING;
    s_last_activity = transfer_now_ms();
    xSemaphoreGive(s_lock);
    printf("\nModo de download ligado.\n  Endereço: %s:%d\n  Código de pareamento: %s\n"
           "  Teste: python pish_client.py --host %s:%d --code %s info\n\n",
           ip, TRANSFER_PORT, code, ip, TRANSFER_PORT, code);
    fflush(stdout);
}

static void do_stop(void)
{
    transfer_state_t state = s_status.state;
    if (state == TRANSFER_OFF) {
        return;
    }
    set_state(TRANSFER_STOPPING, NULL);
    api_stop();
    wifi_link_stop();
    lib_release();
    if (player_wake() != ESP_OK) {
        ESP_LOGE(TAG, "O player não voltou; reinicie a placa (restart).");
    }
    bool changed;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    changed = s_changed;
    xSemaphoreGive(s_lock);
    if (changed) {
        player_load_tracks();  // as músicas novas entram nas playlists
    }
    ESP_LOGI(TAG, "Modo de download encerrado: %lu recebidas, %lu removidas.", (unsigned long)s_status.received,
             (unsigned long)s_status.removed);
    set_state(TRANSFER_OFF, NULL);
}

// Atualiza o estado, a memória e confere os prazos.
static void tick(uint64_t *lost_since)
{
    int rssi = wifi_link_rssi();
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_status.rssi = rssi;
    transfer_state_t state = s_status.state;
    bool live = state == TRANSFER_WAITING || state == TRANSFER_SESSION;
    uint64_t now = transfer_now_ms();
    uint64_t idle = now - s_last_activity;
    if (live) {
        s_status.state = session_active(now) ? TRANSFER_SESSION : TRANSFER_WAITING;
        s_status.idle_s = (uint32_t)(idle / 1000);
    }
    uint32_t heap = esp_get_free_heap_size();
    s_status.heap_free = heap;
    if (heap < s_status.heap_min) {
        s_status.heap_min = heap;
    }
    xSemaphoreGive(s_lock);
    if (!live) {
        *lost_since = 0;
        return;
    }
    if (idle > IDLE_STOP_MS) {
        ESP_LOGI(TAG, "10 min sem pedidos do app: encerrando o modo de download.");
        do_stop();
        return;
    }
    if (!wifi_link_connected()) {
        if (*lost_since == 0) {
            *lost_since = now;
        } else if (now - *lost_since > LOST_WIFI_MS) {
            do_stop();
            fail("O Wi-Fi caiu");
        }
    } else {
        *lost_since = 0;
    }
}

static void transfer_task(void *arg)
{
    uint64_t lost_since = 0;
    for (;;) {
        cmd_t cmd;
        if (xQueueReceive(s_cmds, &cmd, pdMS_TO_TICKS(500)) == pdTRUE) {
            if (cmd == CMD_START) {
                do_stop();
                do_start();
            } else {
                do_stop();
                set_state(TRANSFER_OFF, NULL);  // também tira um erro da tela
            }
        }
        tick(&lost_since);
    }
}

esp_err_t transfer_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_cmds = xQueueCreate(4, sizeof(cmd_t));
    if (s_lock == NULL || s_cmds == NULL) {
        return ESP_ERR_NO_MEM;
    }
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(s_device_id, sizeof(s_device_id), "%02X%02X", mac[4], mac[5]);
    if (xTaskCreate(transfer_task, "transfer", TASK_STACK, NULL, TASK_PRIORITY, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t transfer_start(void)
{
    if (s_cmds == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    set_state(TRANSFER_CONNECTING, NULL);  // a tela já mostra "Conectando"
    cmd_t cmd = CMD_START;
    return xQueueSend(s_cmds, &cmd, pdMS_TO_TICKS(100)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}

void transfer_stop(void)
{
    if (s_cmds != NULL) {
        cmd_t cmd = CMD_STOP;
        xQueueSend(s_cmds, &cmd, pdMS_TO_TICKS(100));
    }
}

bool transfer_active(void)
{
    transfer_state_t s = s_status.state;
    return s != TRANSFER_OFF;
}

void transfer_get_status(transfer_status_t *status)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *status = s_status;
    xSemaphoreGive(s_lock);
}
