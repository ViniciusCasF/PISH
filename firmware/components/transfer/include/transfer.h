// Modo de download: envio de músicas pelo Wi-Fi (Parte 4).
// Documentação: docs/hardware/README.md (Parte 4) e docs/10 §5 (contrato).
//
// No modo de download, a pulseira conecta ao Wi-Fi salvo, abre a API local
// na porta 8080 e mostra um código de pareamento de 6 dígitos. O app (ou o
// script tools/device-sim/pish_client.py) usa o IP e o código para abrir a
// sessão e enviar, listar e remover músicas.
//
// No protótipo, a música pausa enquanto o modo está ligado (Wi-Fi e áudio
// Bluetooth juntos ficam para a subparte 4.8). O modo termina pelo botão de
// voltar, pelo app ou depois de 10 min sem nenhum pedido do app. Ao sair, o
// Wi-Fi desliga e, se algo mudou, a lista de músicas é relida.
//
// Uso:
//   1. transfer_init() no começo (não liga o Wi-Fi).
//   2. transfer_start() e transfer_stop() ligam e desligam o modo.
//   3. transfer_get_status() para a tela.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TRANSFER_OFF,
    TRANSFER_CONNECTING,  // ligando o Wi-Fi
    TRANSFER_WAITING,     // porta aberta, esperando o app
    TRANSFER_SESSION,     // o app está conectado
    TRANSFER_STOPPING,
    TRANSFER_ERROR,       // não conectou (sem rede salva, sem cartão...)
} transfer_state_t;

typedef struct {
    transfer_state_t state;
    char message[64];       // o que mostrar na tela em caso de erro
    char ip[16];
    uint16_t port;
    char code[8];           // código de pareamento
    uint32_t received;      // músicas recebidas nesta vez
    uint32_t removed;
    char current[64];       // música chegando agora ("" se nenhuma)
    uint8_t percent;        // da música atual
    uint64_t bytes;         // bytes recebidos nesta vez
    uint32_t kbps;          // velocidade média de gravação (KB/s)
    int rssi;               // sinal do Wi-Fi (dBm)
    uint32_t idle_s;        // segundos sem pedido do app
    uint32_t heap_free;     // memória livre agora e a menor desde o começo do modo
    uint32_t heap_min;
} transfer_status_t;

esp_err_t transfer_init(void);

// Liga o modo de download (volta na hora; a conexão segue em segundo plano).
esp_err_t transfer_start(void);
void transfer_stop(void);

bool transfer_active(void);
void transfer_get_status(transfer_status_t *status);

// Comandos de teste: wifi_set, wifi_info, dl_start, dl_stop e dl_status.
esp_err_t transfer_register_commands(void);

#ifdef __cplusplus
}
#endif
