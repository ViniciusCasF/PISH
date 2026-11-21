// Interface da pulseira (Partes 3 e 5).
//
// Liga os botões ao player e mostra a música na tela, seguindo o mapa de
// controles do protótipo (docs/hardware/README.md, RH-18). Por enquanto (3.5),
// só a tela "Tocando" e a barra de volume; as listas de playlists entram na
// Parte 5.
//
// Uso: ui_init() depois de input_init() e player_init().

#pragma once

#include <stdbool.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Inicia a tela e cria a tarefa da interface.
esp_err_t ui_init(void);

// Liga ou desliga a interface. Desligada, ela não lê os botões nem desenha,
// e a tela fica livre para os comandos de teste.
void ui_set_enabled(bool enabled);
bool ui_is_enabled(void);

// Registra o comando de teste ui. Chame depois de dev_console_init().
esp_err_t ui_register_commands(void);

#ifdef __cplusplus
}
#endif
