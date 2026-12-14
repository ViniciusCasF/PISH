// Botões da pulseira (Parte 3).
//
// Lê os quatro botões em cruz, o clique do botão giratório (hoje, o botão
// lateral de liga/desliga) e os botões laterais de volume, filtra o ruído
// do contato (repique) e transforma os toques em eventos: clique, duplo
// clique e segurar. O giro do botão giratório é contado pelo contador de
// pulsos do ESP32 (PCNT) e vira um evento a cada clique do giro.
//
// Uso:
//   1. input_init() configura os pinos e começa a ler os botões.
//   2. input_get_event() espera o próximo evento.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    INPUT_BTN_RIGHT,   // direita (GPIO 21)
    INPUT_BTN_LEFT,    // esquerda (GPIO 22)
    INPUT_BTN_UP,      // cima (GPIO 16)
    INPUT_BTN_DOWN,    // baixo (GPIO 17)
    INPUT_BTN_CLICK,   // clique do botão giratório (GPIO 4); com o anel, o botão lateral de liga/desliga
    INPUT_BTN_VOL_UP,   // volume + na lateral (GPIO 34, resistor de 10 kΩ para o 3V3; RH-24)
    INPUT_BTN_VOL_DOWN, // volume − na lateral (GPIO 36, resistor de 10 kΩ para o 3V3; RH-24)
    INPUT_BTN_COUNT,
} input_button_t;

typedef enum {
    INPUT_EVT_CLICK,         // apertou e soltou
    INPUT_EVT_DOUBLE_CLICK,  // dois cliques rápidos
    INPUT_EVT_LONG_PRESS,    // segurou (o evento vem enquanto o botão ainda está apertado)
    INPUT_EVT_TURN,          // girou o botão giratório (veja "turn")
} input_event_type_t;

typedef struct {
    input_button_t button;   // não vale para INPUT_EVT_TURN
    input_event_type_t type;
    int turn;                // INPUT_EVT_TURN: cliques do giro; positivo = horário
} input_event_t;

// Tempos dos eventos, em ms.
#define INPUT_DEBOUNCE_MS      20   // o contato precisa ficar estável por esse tempo
#define INPUT_DOUBLE_CLICK_MS  300  // intervalo máximo entre os dois cliques
#define INPUT_LONG_PRESS_MS    800  // tempo apertado para contar como "segurou"
#define INPUT_STEPS_PER_TURN   4    // passos do contador em cada clique do giro (medido no pins)

// Configura os pinos, o contador do giratório e cria a tarefa que lê os
// botões a cada 10 ms.
esp_err_t input_init(void);

// Espera até timeout_ms pelo próximo evento. Devolve false se não houver.
bool input_get_event(input_event_t *event, uint32_t timeout_ms);

// Descarta os eventos que ainda não foram lidos.
void input_flush(void);

// Liga ou desliga o duplo clique de um botão (padrão: desligado em todos, pois
// o mapa de controles não usa). Desligado, o clique sai na hora em que o botão
// é solto; ligado, o clique simples espera 300 ms por um segundo clique.
void input_set_double_click(input_button_t button, bool enabled);

// Muda o tempo de "segurar" de um botão (padrão: INPUT_LONG_PRESS_MS).
void input_set_long_press_ms(input_button_t button, uint32_t ms);

// Pausa a leitura (para outro teste usar os pinos) e retoma. Ao retomar, os
// pinos são configurados de novo e um botão que já estiver apertado só conta
// depois de ser solto.
void input_pause(bool paused);

// Verdadeiro enquanto o comando input_test estiver rodando: ele lê os eventos,
// e a interface não deve ler junto (cada evento só chega a um dos dois).
bool input_test_running(void);

const char *input_button_name(input_button_t button);
const char *input_event_name(input_event_type_t type);

// Registra o comando de teste input_test. Chame depois de dev_console_init().
esp_err_t input_register_commands(void);

#ifdef __cplusplus
}
#endif
