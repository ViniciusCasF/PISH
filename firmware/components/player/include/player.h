// Player de música (Parte 2).
//
// Toca os MP3 do cartão no fone Bluetooth: lê e decodifica numa tarefa
// própria (núcleo 1) e entrega o áudio ao bt_audio por um buffer de ~93 ms.
// Guarda o volume, a música e a posição na NVS, para continuar de onde parou.
//
// Uso:
//   1. player_init() cria a tarefa e lê o volume e a posição salvos.
//   2. player_load_tracks() monta o cartão (se preciso) e lista as músicas.
//   3. player_play(), player_pause(), player_next()... controlam a música.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PLAYER_STOPPED,
    PLAYER_PLAYING,
    PLAYER_PAUSED,
} player_state_t;

typedef struct {
    player_state_t state;
    int track;               // índice da música atual (0 = primeira), -1 se nenhuma
    size_t track_count;
    char name[96];           // nome do arquivo da música atual
    uint32_t position_ms;    // posição que está saindo no fone
    uint32_t duration_ms;
    uint32_t sample_rate;    // taxa do arquivo (o fone sempre recebe 44,1 kHz)
    uint8_t channels;
    uint16_t bitrate_kbps;
    int volume;              // 0 a 100
    uint32_t underruns;      // vezes que o buffer esvaziou tocando (engasgos)
    bool radio;              // modo rádio ligado
    uint32_t dropped_ms;     // áudio descartado no modo rádio (o fone ficou sem sinal)
    uint32_t buffer_ms;      // áudio guardado no buffer
    uint32_t buffer_min_ms;  // menor nível do buffer desde a última consulta
    uint32_t stack_free;     // pilha livre da tarefa, em bytes (o menor valor já visto)
} player_status_t;

typedef struct {
    uint32_t sample_rate;
    uint8_t channels;
    uint16_t bitrate_kbps;
    bool vbr;
    uint32_t duration_ms;    // estimada pelo cabeçalho
    uint32_t decoded_ms;     // áudio decodificado no teste
    uint32_t decode_time_ms; // tempo que o ESP32 levou (leitura do cartão incluída)
    uint32_t frames;         // quadros MP3 decodificados
    bool complete;           // chegou ao fim do arquivo sem erro
} player_file_info_t;

// Cria a tarefa do player e lê o volume e a posição salvos.
esp_err_t player_init(void);

// Monta o cartão, se preciso, e atualiza a lista de músicas. Para a música.
esp_err_t player_load_tracks(void);

size_t player_track_count(void);

// Copia o nome da música "index" (sem o "/sdcard/"). Devolve false se não existir.
bool player_track_name(size_t index, char *out, size_t size);

// Toca a música "index" do começo. Com index = -1: continua a pausada ou,
// parada, retoma a última música de onde parou.
esp_err_t player_play(int index);
esp_err_t player_pause(void);
esp_err_t player_toggle(void);  // tocar/pausar, para o botão
esp_err_t player_stop(void);
esp_err_t player_next(void);
esp_err_t player_prev(void);    // depois de 3 s, volta ao começo da música atual

esp_err_t player_set_volume(int volume);  // 0 a 100

// Modo rádio (ligado por padrão): se o sinal cai por mais de 300 ms, a música
// segue o relógio e o trecho perdido é descartado; quando o sinal volta, ela
// está onde estaria. Com o sinal bom, nada é descartado. Desligado, a música
// espera o sinal voltar.
void player_set_radio(bool on);
bool player_get_radio(void);
int player_get_volume(void);

void player_get_status(player_status_t *status);

// Abre a música "index", mostra o formato e decodifica "decode_ms" de áudio
// (0 = o arquivo inteiro) para medir a velocidade. Só com o player parado.
esp_err_t player_file_info(size_t index, uint32_t decode_ms, player_file_info_t *info);

// Registra os comandos de teste: tracks, rescan, play, pause, stop, next,
// prev, vol, radio, status, diag e mp3_info.
esp_err_t player_register_commands(void);

#ifdef __cplusplus
}
#endif
