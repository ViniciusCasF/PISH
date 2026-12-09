// Ponto de entrada do firmware da pulseira SoundWatch.
// Cada parte do plano é um componente em components/; aqui só se
// inicializa o sistema e se liga o console de testes.

#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"

#include "bt_audio.h"
#include "dev_console.h"
#include "display.h"
#include "hw_check.h"
#include "input.h"
#include "player.h"
#include "storage.h"
#include "transfer.h"
#include "ui.h"

static const char *TAG = "main";

// A NVS guarda configurações, como o fone pareado (Parte 1).
static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    init_nvs();

    ESP_LOGI(TAG, "SoundWatch iniciando (ESP-IDF %s)", esp_get_idf_version());

    ESP_ERROR_CHECK(dev_console_init());

    // Parte 1: conexão com o fone. Se o Bluetooth falhar, o console continua
    // funcionando para o diagnóstico.
    esp_err_t err = bt_audio_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "O Bluetooth não iniciou: %s", esp_err_to_name(err));
    }
    ESP_ERROR_CHECK(bt_audio_register_commands());

    // Parte 2: cartão e player. Sem cartão, os comandos continuam disponíveis
    // e o "rescan" monta o cartão depois.
    ESP_ERROR_CHECK(storage_register_commands());
    err = player_init();
    if (err == ESP_OK) {
        player_load_tracks();
    } else {
        ESP_LOGE(TAG, "O player não iniciou: %s", esp_err_to_name(err));
    }
    ESP_ERROR_CHECK(player_register_commands());

    // Parte 3: botões, teste da montagem e tela.
    err = input_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Os botões não iniciaram: %s", esp_err_to_name(err));
    }
    ESP_ERROR_CHECK(input_register_commands());
    ESP_ERROR_CHECK(display_register_commands());
    ESP_ERROR_CHECK(hw_check_register_commands());

    // Parte 4: envio de músicas pelo Wi-Fi. O Wi-Fi só liga no modo de
    // download (tela "Receber músicas" ou comando dl_start).
    err = transfer_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "O modo de download não iniciou: %s", esp_err_to_name(err));
    }
    ESP_ERROR_CHECK(transfer_register_commands());

    // Interface: os botões controlam a música e a tela mostra a faixa.
    err = ui_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "A interface não iniciou: %s", esp_err_to_name(err));
    }
    ESP_ERROR_CHECK(ui_register_commands());

    // As próximas partes registram os comandos de teste aqui,
    // antes de o console começar a ler o terminal.
    ESP_ERROR_CHECK(dev_console_start());
}
