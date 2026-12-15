// Console de testes no terminal (Parte 0, subparte 0.4).
//
// Uso:
//   1. dev_console_init() cria o console e registra os comandos básicos
//      (help, info, mem e restart).
//   2. Cada componente registra os próprios comandos de teste com
//      dev_console_register().
//   3. dev_console_start() começa a ler o terminal.

#pragma once

#include "esp_console.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Cria o console na UART do USB e registra os comandos básicos.
esp_err_t dev_console_init(void);

// Registra um comando de teste. Chame depois de dev_console_init().
esp_err_t dev_console_register(const esp_console_cmd_t *cmd);

// Começa a ler os comandos digitados no terminal.
esp_err_t dev_console_start(void);

#ifdef __cplusplus
}
#endif
