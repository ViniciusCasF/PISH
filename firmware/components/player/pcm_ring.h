// Buffer circular de áudio entre o decodificador e o Bluetooth.
//
// Um único escritor (a tarefa do player) e um único leitor (a tarefa do
// Bluetooth). A cópia dos dados acontece fora da trava, que só protege os
// índices; assim o Bluetooth nunca espera pela cópia do decodificador.
// Só o escritor pode esvaziar o buffer (pcm_ring_reset).

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"

typedef struct {
    uint8_t *buf;
    size_t size;
    size_t head;   // próxima escrita
    size_t tail;   // próxima leitura
    size_t used;
    uint32_t gen;  // muda a cada pcm_ring_reset
    portMUX_TYPE lock;
} pcm_ring_t;

// Usa "buf" (de "size" bytes) como espaço do buffer.
void pcm_ring_init(pcm_ring_t *r, uint8_t *buf, size_t size);

// Escreve até "len" bytes e devolve quantos couberam. Não bloqueia.
size_t pcm_ring_write(pcm_ring_t *r, const uint8_t *data, size_t len);

// Lê até "len" bytes e devolve quantos leu. Não bloqueia.
size_t pcm_ring_read(pcm_ring_t *r, uint8_t *out, size_t len);

// Esvazia o buffer. Só o escritor chama.
void pcm_ring_reset(pcm_ring_t *r);

size_t pcm_ring_used(pcm_ring_t *r);
