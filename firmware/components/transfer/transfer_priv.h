// Ligações internas do componente transfer (Parte 4).
//
// O servidor da API (api.c) só fala com o resto do firmware por estas
// funções, implementadas em transfer.c. Nos testes do computador, um arquivo
// de teste implementa as mesmas funções e roda o api.c de verdade.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TRANSFER_PORT 8080

// Servidor HTTP da API local (api.c).
esp_err_t api_start(uint16_t port);
void api_stop(void);

// Relógio em milissegundos desde que ligou.
uint64_t transfer_now_ms(void);

// Um pedido autorizado chegou (adia o fim do modo por inatividade).
void transfer_note_activity(void);

// Bytes gravados de um envio: título, quanto já chegou, tamanho total e o
// tempo gasto neste trecho (para a tela e a velocidade média).
void transfer_note_progress(const char *title, uint64_t offset, uint64_t size, uint32_t bytes, uint32_t ms);

// Uma música entrou (added) ou saiu do cartão: a lista do player precisa ser
// relida ao sair do modo.
void transfer_note_changed(bool added);

// O app pediu para encerrar o modo (DELETE /session?stop_mode=true).
void transfer_request_stop(void);

// O app mandou a hora (client_time, ISO 8601 em UTC).
void transfer_set_clock(const char *iso_utc);

// Espaço do cartão, em bytes.
void transfer_space(uint64_t *total, uint64_t *free_bytes);

// Identificação para o GET /info.
const char *transfer_firmware_version(void);
const char *transfer_device_id(void);

#ifdef __cplusplus
}
#endif
