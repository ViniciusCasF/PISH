// Cartão microSD por SPI (Parte 2, subparte 2.1).
// Documentação oficial: docs/hardware/README.md. Pinos na tabela 4.2.

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "sdkconfig.h"
#include "sdmmc_cmd.h"

#include "storage.h"

// Nomes longos e com acento só funcionam com estas opções do sdkconfig.defaults.
#if !CONFIG_FATFS_LFN_HEAP || !CONFIG_FATFS_API_ENCODING_UTF_8
#error "Apague o arquivo firmware/sdkconfig e compile de novo: ele foi gerado antes das opções de nomes longos (UTF-8) do sdkconfig.defaults."
#endif

static const char *TAG = "storage";

// Pinos da tabela 4.2 (VSPI). Mudou um pino? Atualize a tabela antes.
#define PIN_SCK   18
#define PIN_MISO  5   // trocado com o CS em 12/12/2026 (placa montada)
#define PIN_MOSI  23
#define PIN_CS    19
#define SPI_HOST_ID SPI3_HOST  // VSPI
#define MOUNT_ATTEMPTS  3
#define MOUNT_RETRY_MS  200

#define SPEED_BUF_SIZE  8192
#define SPEED_MAX_BYTES (8 * 1024 * 1024)

static sdmmc_card_t *s_card;
// O barramento SPI do cartão é iniciado uma vez e fica ligado: soltar e pegar
// de novo o canal de DMA a cada tentativa falha no ESP-IDF 6.1 ("no available
// dma channel") e derruba o ESP32 no sd_mount seguinte.
static bool s_bus_ready;

static esp_err_t bus_init(void)
{
    if (s_bus_ready) {
        return ESP_OK;
    }
    spi_bus_config_t bus = {
        .mosi_io_num = PIN_MOSI,
        .miso_io_num = PIN_MISO,
        .sclk_io_num = PIN_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };
    esp_err_t err = spi_bus_initialize(SPI_HOST_ID, &bus, SDSPI_DEFAULT_DMA);
    if (err == ESP_ERR_INVALID_STATE) {
        err = ESP_OK;  // já estava iniciado
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Não foi possível iniciar o barramento SPI: %s", esp_err_to_name(err));
        return err;
    }
    gpio_pullup_en(PIN_MISO);  // ajuda quando o módulo não tem resistor no MISO
    s_bus_ready = true;
    return ESP_OK;
}

esp_err_t storage_mount(void)
{
    if (s_card != NULL) {
        return ESP_OK;
    }

    esp_err_t err = bus_init();
    if (err != ESP_OK) {
        return err;
    }

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI_HOST_ID;

    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.gpio_cs = PIN_CS;
    slot.host_id = SPI_HOST_ID;

    esp_vfs_fat_mount_config_t mount = {
        .format_if_mount_failed = false,  // nunca apaga o cartão de ninguém
        .max_files = 8,  // player, envio pelo Wi-Fi, índice e registro (Parte 4)
        .allocation_unit_size = 16 * 1024,
        .disk_status_check_enable = true,  // percebe a retirada do cartão
    };

    // Depois de um reinício sem tirar o USB, o cartão pode estar no meio de um
    // comando e não responder à primeira tentativa: tenta mais duas vezes.
    for (int attempt = 1; attempt <= MOUNT_ATTEMPTS; attempt++) {
        err = esp_vfs_fat_sdspi_mount(STORAGE_MOUNT_POINT, &host, &slot, &mount, &s_card);
        if (err == ESP_OK || err == ESP_FAIL || attempt == MOUNT_ATTEMPTS) {
            break;  // ESP_FAIL: o cartão respondeu, então tentar de novo não adianta
        }
        ESP_LOGW(TAG, "O cartão não respondeu (%s). Tentando de novo...", esp_err_to_name(err));
        s_card = NULL;
        vTaskDelay(pdMS_TO_TICKS(MOUNT_RETRY_MS));
    }
    if (err != ESP_OK) {
        s_card = NULL;  // o barramento continua iniciado para a próxima tentativa
        if (err == ESP_FAIL) {
            ESP_LOGE(TAG, "O cartão respondeu, mas não está em FAT32. Formate no computador.");
        } else {
            ESP_LOGE(TAG, "Cartão não encontrado (%s). Confira o cartão e os fios: SCK 18, "
                          "MISO 5, MOSI 23, CS 19, 3V3 e GND.", esp_err_to_name(err));
        }
        return err;
    }

    uint64_t total = 0;
    uint64_t free_bytes = 0;
    storage_get_space(&total, &free_bytes);
    ESP_LOGI(TAG, "Cartão montado em %s: %lu MB, %lu MB livres.", STORAGE_MOUNT_POINT,
             (unsigned long)(total / (1024 * 1024)), (unsigned long)(free_bytes / (1024 * 1024)));
    return ESP_OK;
}

esp_err_t storage_unmount(void)
{
    if (s_card == NULL) {
        return ESP_OK;
    }
    esp_err_t err = esp_vfs_fat_sdcard_unmount(STORAGE_MOUNT_POINT, s_card);
    s_card = NULL;  // o barramento continua iniciado (ver bus_init)
    ESP_LOGI(TAG, "Cartão desmontado.");
    return err;
}

bool storage_is_mounted(void)
{
    return s_card != NULL;
}

bool storage_card_ok(void)
{
    return s_card != NULL && sdmmc_get_status(s_card) == ESP_OK;
}

esp_err_t storage_get_space(uint64_t *total, uint64_t *free_bytes)
{
    if (s_card == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    return esp_vfs_fat_info(STORAGE_MOUNT_POINT, total, free_bytes);
}

void storage_print_card_info(void)
{
    if (s_card == NULL) {
        printf("Cartão não montado.\n");
        return;
    }
    sdmmc_card_print_info(stdout, s_card);
}

esp_err_t storage_read_speed(const char *path, uint32_t *kbytes_per_s, uint32_t *bytes_read)
{
    if (s_card == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return ESP_ERR_NOT_FOUND;
    }
    uint8_t *buf = malloc(SPEED_BUF_SIZE);
    if (buf == NULL) {
        close(fd);
        return ESP_ERR_NO_MEM;
    }

    uint32_t total = 0;
    esp_err_t err = ESP_OK;
    int64_t start = esp_timer_get_time();
    while (total < SPEED_MAX_BYTES) {
        ssize_t n = read(fd, buf, SPEED_BUF_SIZE);
        if (n < 0) {
            err = ESP_FAIL;
            break;
        }
        if (n == 0) {
            break;
        }
        total += (uint32_t)n;
    }
    int64_t elapsed_us = esp_timer_get_time() - start;
    free(buf);
    close(fd);

    if (elapsed_us <= 0) {
        elapsed_us = 1;
    }
    *bytes_read = total;
    *kbytes_per_s = (uint32_t)((uint64_t)total * 1000000ULL / 1024ULL / (uint64_t)elapsed_us);
    return err;
}
