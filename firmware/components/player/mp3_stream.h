// Leitura e decodificação de um arquivo MP3 (Parte 2).
//
// Lê o arquivo aos poucos, decodifica com o minimp3 e entrega o áudio sempre
// em PCM de 16 bits, estéreo, 44,1 kHz, o formato que o Bluetooth envia:
// arquivos mono viram estéreo e outras taxas (48 kHz, 32 kHz...) são
// convertidas por interpolação linear.
//
// Não usa nada do ESP-IDF, então também roda nos testes do computador.
// Atenção: o minimp3 usa uns 16 KB de pilha por quadro decodificado.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "minimp3.h"

#define MP3_OUT_RATE   44100       // taxa de saída
#define MP3_IN_BUF     (8 * 1024)  // buffer de leitura do arquivo (5 quadros de 320 kbps)

typedef enum {
    MP3_OK = 0,
    MP3_END = 1,          // fim do arquivo
    MP3_ERR_IO = -1,      // erro de leitura (por exemplo, cartão removido)
    MP3_ERR_FORMAT = -2,  // não é um MP3 válido
} mp3_result_t;

typedef struct {
    uint32_t sample_rate;   // taxa do arquivo
    uint8_t channels;       // 1 ou 2
    uint16_t bitrate_kbps;  // do primeiro quadro (média, se for VBR com cabeçalho Xing)
    bool vbr;               // taxa variável
    uint32_t duration_ms;   // estimada pelo cabeçalho Xing/VBRI ou pela taxa constante
    uint32_t data_start;    // onde começa o áudio (depois da etiqueta ID3)
    uint32_t data_end;      // onde termina o áudio (antes da etiqueta ID3v1)
    uint32_t file_size;
} mp3_info_t;

typedef struct {
    int fd;
    mp3dec_t dec;
    mp3_info_t info;

    uint8_t *in;            // buffer de leitura (MP3_IN_BUF bytes, alinhado em 4, dado pelo chamador)
    size_t in_len;          // bytes válidos em "in"
    size_t in_pos;          // próximo byte a decodificar
    uint32_t in_file_pos;   // posição no arquivo de in[0]
    bool eof;

    int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];  // um quadro decodificado
    int pcm_count;          // amostras em "pcm" (contando os dois canais)
    int pcm_pos;
    int pcm_channels;
    uint32_t pcm_rate;

    int16_t a[2], b[2];     // amostras vizinhas da interpolação
    uint32_t phase;         // posição entre a e b, em 1/44100 de amostra

    uint32_t junk;          // bytes seguidos sem áudio
    uint32_t frames;        // quadros decodificados
    uint32_t frame_offset;  // posição no arquivo do último quadro decodificado
    uint32_t start_ms;      // posição de partida (ao continuar de onde parou)
    uint64_t out_frames;    // amostras estéreo entregues
} mp3_stream_t;

// Deixa o leitor fechado. Chame uma vez antes do primeiro open.
void mp3_stream_init(mp3_stream_t *s);

// Abre o arquivo, lê as informações e posiciona em "offset" (0 = começo).
// Se outro arquivo estiver aberto, fecha antes.
// "in_buf" precisa ter MP3_IN_BUF bytes, começar num endereço múltiplo de 4
// e ficar válido até o close.
mp3_result_t mp3_stream_open(mp3_stream_t *s, const char *path, uint32_t offset, uint8_t *in_buf);

// Entrega até "max_frames" amostras estéreo em "out" e devolve quantas
// entregou. Se devolver menos, "result" diz o motivo (fim ou erro).
int mp3_stream_read(mp3_stream_t *s, int16_t *out, int max_frames, mp3_result_t *result);

// Posição atual da decodificação, em ms.
uint32_t mp3_stream_position_ms(const mp3_stream_t *s);

void mp3_stream_close(mp3_stream_t *s);
