// Buffer circular de áudio entre o decodificador e o Bluetooth (Parte 2).

#include <string.h>

#include "pcm_ring.h"

void pcm_ring_init(pcm_ring_t *r, uint8_t *buf, size_t size)
{
    r->buf = buf;
    r->size = size;
    r->head = 0;
    r->tail = 0;
    r->used = 0;
    r->gen = 0;
    portMUX_INITIALIZE(&r->lock);
}

// Copia de/para o buffer, dando a volta no fim.
static void copy_in(pcm_ring_t *r, size_t pos, const uint8_t *data, size_t len)
{
    size_t first = r->size - pos;
    if (first > len) {
        first = len;
    }
    memcpy(r->buf + pos, data, first);
    memcpy(r->buf, data + first, len - first);
}

static void copy_out(pcm_ring_t *r, size_t pos, uint8_t *out, size_t len)
{
    size_t first = r->size - pos;
    if (first > len) {
        first = len;
    }
    memcpy(out, r->buf + pos, first);
    memcpy(out + first, r->buf, len - first);
}

size_t pcm_ring_write(pcm_ring_t *r, const uint8_t *data, size_t len)
{
    portENTER_CRITICAL(&r->lock);
    size_t free_bytes = r->size - r->used;
    size_t head = r->head;
    portEXIT_CRITICAL(&r->lock);

    size_t n = len < free_bytes ? len : free_bytes;
    if (n == 0) {
        return 0;
    }
    copy_in(r, head, data, n);  // o leitor não mexe no espaço livre

    portENTER_CRITICAL(&r->lock);
    r->head = (head + n) % r->size;
    r->used += n;
    portEXIT_CRITICAL(&r->lock);
    return n;
}

size_t pcm_ring_read(pcm_ring_t *r, uint8_t *out, size_t len)
{
    portENTER_CRITICAL(&r->lock);
    size_t used = r->used;
    size_t tail = r->tail;
    uint32_t gen = r->gen;
    portEXIT_CRITICAL(&r->lock);

    size_t n = len < used ? len : used;
    if (n == 0) {
        return 0;
    }
    copy_out(r, tail, out, n);  // o escritor não mexe no espaço ocupado

    portENTER_CRITICAL(&r->lock);
    if (r->gen == gen) {
        r->tail = (tail + n) % r->size;
        r->used -= n;
    } else {
        n = 0;  // o buffer foi esvaziado durante a cópia: descarta o que leu
    }
    portEXIT_CRITICAL(&r->lock);
    return n;
}

void pcm_ring_reset(pcm_ring_t *r)
{
    portENTER_CRITICAL(&r->lock);
    r->head = 0;
    r->tail = 0;
    r->used = 0;
    r->gen++;
    portEXIT_CRITICAL(&r->lock);
}

size_t pcm_ring_used(pcm_ring_t *r)
{
    portENTER_CRITICAL(&r->lock);
    size_t used = r->used;
    portEXIT_CRITICAL(&r->lock);
    return used;
}
