// Conexão com o Wi-Fi de casa. Ver wifi_link.h.

#include "wifi_link.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs.h"

static const char *TAG = "wifi";

#define NVS_NS     "wifi"
#define BIT_GOT_IP BIT0
#define BIT_FAILED BIT1
#define MAX_RETRY  5

static EventGroupHandle_t s_events;
static esp_netif_t *s_netif;
static esp_event_handler_instance_t s_wifi_handler;
static esp_event_handler_instance_t s_ip_handler;
static volatile bool s_running;
static volatile bool s_connected;
static int s_retries;

esp_err_t wifi_link_save(const char *ssid, const char *password)
{
    if (ssid == NULL || ssid[0] == '\0' || strlen(ssid) >= WIFI_SSID_MAX ||
        (password != NULL && strlen(password) >= WIFI_PASS_MAX)) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_str(h, "ssid", ssid);
    if (err == ESP_OK) {
        err = nvs_set_str(h, "pass", password ? password : "");
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

bool wifi_link_saved(char *ssid, size_t ssid_size, char *password, size_t pass_size)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    size_t len = ssid_size;
    bool ok = nvs_get_str(h, "ssid", ssid, &len) == ESP_OK && ssid[0] != '\0';
    if (ok && password != NULL) {
        len = pass_size;
        if (nvs_get_str(h, "pass", password, &len) != ESP_OK) {
            password[0] = '\0';
        }
    }
    nvs_close(h);
    return ok;
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_connected = false;
        const wifi_event_sta_disconnected_t *d = data;
        if (!s_running) {
            return;
        }
        if (s_retries < MAX_RETRY) {
            s_retries++;
            ESP_LOGW(TAG, "Sem conexão (motivo %d); tentando de novo (%d).", d->reason, s_retries);
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_events, BIT_FAILED);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_retries = 0;
        s_connected = true;
        xEventGroupSetBits(s_events, BIT_GOT_IP);
    }
}

esp_err_t wifi_link_start(uint32_t timeout_ms, char ip[16])
{
    char ssid[WIFI_SSID_MAX], pass[WIFI_PASS_MAX];
    if (!wifi_link_saved(ssid, sizeof(ssid), pass, sizeof(pass))) {
        return ESP_ERR_NOT_FOUND;
    }
    if (s_running) {
        wifi_link_stop();
    }
    if (s_events == NULL) {
        s_events = xEventGroupCreate();
        if (s_events == NULL) {
            return ESP_ERR_NO_MEM;
        }
        ESP_ERROR_CHECK(esp_netif_init());
        esp_err_t err = esp_event_loop_create_default();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {  // já criado por outra parte
            return err;
        }
    }
    xEventGroupClearBits(s_events, BIT_GOT_IP | BIT_FAILED);
    s_retries = 0;
    s_netif = esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_wifi_init(&init);
    if (err != ESP_OK) {
        esp_netif_destroy_default_wifi(s_netif);
        s_netif = NULL;
        return err;
    }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);  // a rede fica só na nossa NVS
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL, &s_wifi_handler);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL, &s_ip_handler);

    wifi_config_t cfg = {0};
    memcpy(cfg.sta.ssid, ssid, strlen(ssid));
    memcpy(cfg.sta.password, pass, strlen(pass));
    cfg.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;  // aceita hotspot de celular
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &cfg);
    s_running = true;
    ESP_LOGI(TAG, "Conectando a \"%s\"...", ssid);
    err = esp_wifi_start();
    if (err != ESP_OK) {
        wifi_link_stop();
        return err;
    }
    EventBits_t bits = xEventGroupWaitBits(s_events, BIT_GOT_IP | BIT_FAILED, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(timeout_ms));
    if (!(bits & BIT_GOT_IP)) {
        ESP_LOGE(TAG, "Não conectou a \"%s\".", ssid);
        wifi_link_stop();
        return ESP_ERR_TIMEOUT;
    }
    esp_netif_ip_info_t info;
    esp_netif_get_ip_info(s_netif, &info);
    esp_ip4addr_ntoa(&info.ip, ip, 16);
    ESP_LOGI(TAG, "Conectado a \"%s\": %s (sinal %d dBm).", ssid, ip, wifi_link_rssi());
    return ESP_OK;
}

void wifi_link_stop(void)
{
    if (!s_running && s_netif == NULL) {
        return;
    }
    s_running = false;
    s_connected = false;
    esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, s_wifi_handler);
    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, s_ip_handler);
    esp_wifi_disconnect();
    esp_wifi_stop();
    esp_wifi_deinit();  // devolve os buffers do Wi-Fi
    if (s_netif != NULL) {
        esp_netif_destroy_default_wifi(s_netif);
        s_netif = NULL;
    }
    ESP_LOGI(TAG, "Wi-Fi desligado.");
}

bool wifi_link_connected(void)
{
    return s_connected;
}

int wifi_link_rssi(void)
{
    wifi_ap_record_t ap;
    if (!s_connected || esp_wifi_sta_get_ap_info(&ap) != ESP_OK) {
        return 0;
    }
    return ap.rssi;
}
