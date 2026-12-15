// Console de testes no terminal (Parte 0, subparte 0.4).

#include <stdio.h>

#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"

#include "dev_console.h"

static const char *TAG = "dev_console";

static esp_console_repl_t *s_repl = NULL;

// info: dados da placa e do firmware, para conferir a montagem.
static int cmd_info(int argc, char **argv)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);

    uint32_t flash_size = 0;
    esp_flash_get_size(NULL, &flash_size);

    uint8_t bt_mac[6] = {0};
    esp_read_mac(bt_mac, ESP_MAC_BT);

    const esp_app_desc_t *app = esp_app_get_description();

    printf("Chip:        %s, revisão v%d.%d, %d núcleos\n",
           chip.model == CHIP_ESP32 ? "ESP32" : "não é o ESP32 clássico",
           chip.revision / 100, chip.revision % 100, chip.cores);
    printf("Rádios:      Wi-Fi %s, Bluetooth Clássico %s, BLE %s\n",
           (chip.features & CHIP_FEATURE_WIFI_BGN) ? "sim" : "não",
           (chip.features & CHIP_FEATURE_BT) ? "sim" : "não",
           (chip.features & CHIP_FEATURE_BLE) ? "sim" : "não");
    printf("Flash:       %lu MB\n", (unsigned long)(flash_size / (1024 * 1024)));
    printf("MAC BT:      %02x:%02x:%02x:%02x:%02x:%02x\n",
           bt_mac[0], bt_mac[1], bt_mac[2], bt_mac[3], bt_mac[4], bt_mac[5]);
    printf("Firmware:    %s %s, compilado em %s %s\n",
           app->project_name, app->version, app->date, app->time);
    printf("ESP-IDF:     %s\n", app->idf_ver);
    return 0;
}

// mem: memória livre, para acompanhar o consumo de cada parte.
static int cmd_mem(int argc, char **argv)
{
    printf("Livre agora:        %lu bytes\n", (unsigned long)esp_get_free_heap_size());
    printf("Menor já registrado: %lu bytes\n", (unsigned long)esp_get_minimum_free_heap_size());
    printf("Maior bloco livre:  %lu bytes\n",
           (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return 0;
}

// restart: reinicia a placa.
static int cmd_restart(int argc, char **argv)
{
    printf("Reiniciando...\n");
    esp_restart();
    return 0;
}

esp_err_t dev_console_init(void)
{
    if (s_repl != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_console_repl_config_t repl_config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_config.prompt = "soundwatch>";
    repl_config.max_cmdline_length = 256;

    esp_console_dev_uart_config_t uart_config = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    esp_err_t err = esp_console_new_repl_uart(&uart_config, &repl_config, &s_repl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Não foi possível criar o console: %s", esp_err_to_name(err));
        return err;
    }

    const esp_console_cmd_t commands[] = {
        {.command = "info", .help = "Mostra os dados da placa e do firmware", .func = &cmd_info},
        {.command = "mem", .help = "Mostra a memória livre", .func = &cmd_mem},
        {.command = "restart", .help = "Reinicia a placa", .func = &cmd_restart},
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        err = esp_console_cmd_register(&commands[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return esp_console_register_help_command();
}

esp_err_t dev_console_register(const esp_console_cmd_t *cmd)
{
    if (s_repl == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    return esp_console_cmd_register(cmd);
}

esp_err_t dev_console_start(void)
{
    if (s_repl == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    printf("\nConsole de testes da SoundWatch. Digite \"help\" para ver os comandos.\n");
    return esp_console_start_repl(s_repl);
}
