// Lógica de um botão: filtro de repique e eventos. Não depende do ESP-IDF,
// para poder ser testada no computador.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "input.h"

typedef enum {
    BTN_IDLE,           // solto
    BTN_PRESSED,        // primeiro aperto, esperando soltar ou dar o tempo de segurar
    BTN_WAIT_SECOND,    // soltou: esperando um segundo clique
    BTN_WAIT_RELEASE,   // o evento já saiu: só espera soltar
    BTN_BLOCKED,        // estava apertado ao começar: só conta depois de soltar
} button_phase_t;

typedef struct {
    bool double_click;      // duplo clique ligado
    uint32_t long_ms;       // tempo apertado para contar como "segurou"
    bool raw;               // última leitura (true = apertado)
    bool stable;            // estado depois do filtro
    uint32_t raw_since_ms;  // desde quando a leitura está igual
    button_phase_t phase;
    uint32_t phase_since_ms;
} button_state_t;

typedef void (*button_emit_t)(input_event_type_t type, void *ctx);

// Começa um botão. Se ele já estiver apertado, fica bloqueado até ser solto.
void button_init(button_state_t *b, bool pressed, uint32_t now_ms, bool double_click);

// Atualiza com uma leitura nova (true = apertado) e chama emit para cada evento.
void button_update(button_state_t *b, bool pressed, uint32_t now_ms, button_emit_t emit, void *ctx);
