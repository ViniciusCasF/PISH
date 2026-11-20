// Teste da montagem (Parte 3): confere os fios dos botões, do botão
// giratório e da tela, sem precisar de multímetro.
//
//   hw_check          procura fios no GND, no 3V3 ou encostados uns nos outros
//   pins [segundos]   mostra ao vivo cada botão e o giratório

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Registra os comandos hw_check e pins. Chame depois de dev_console_init().
esp_err_t hw_check_register_commands(void);

#ifdef __cplusplus
}
#endif
