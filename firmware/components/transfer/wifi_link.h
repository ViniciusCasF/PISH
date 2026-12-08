// Conexão com o Wi-Fi de casa (subparte 4.1).
//
// O Wi-Fi só liga no modo de download e desliga ao sair, para devolver a
// memória (uns 40 KB) e não disputar o rádio com o Bluetooth. A rede e a
// senha ficam na NVS (namespace "wifi"); por enquanto, vêm do terminal
// (comando wifi_set). Depois virão do app, por BLE (RH-05).

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WIFI_SSID_MAX 33
#define WIFI_PASS_MAX 65

esp_err_t wifi_link_save(const char *ssid, const char *password);
// Devolve false se não houver rede salva.
bool wifi_link_saved(char *ssid, size_t ssid_size, char *password, size_t pass_size);

// Liga o Wi-Fi e conecta. Espera até timeout_ms pelo IP.
esp_err_t wifi_link_start(uint32_t timeout_ms, char ip[16]);
// Desconecta, desliga e libera a memória do Wi-Fi.
void wifi_link_stop(void);

bool wifi_link_connected(void);
// Força do sinal da rede (dBm), ou 0 se desconectado.
int wifi_link_rssi(void);

#ifdef __cplusplus
}
#endif
