// Leitura e decodificação de um arquivo MP3 (Parte 2, subpartes 2.2 e 2.5).

#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "mp3_stream.h"

#define REFILL_AT  (4 * 1024)    // lê mais quando sobram menos bytes que isso
#define MAX_JUNK   (128 * 1024)  // bytes seguidos sem áudio antes de desistir
#define MAX_ID3    4             // etiquetas ID3v2 seguidas no começo
#define FRAC_MUL   48693         // 32768 * 65536 / 44100: fase para fração Q15

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int read_at(int fd, uint32_t pos, uint8_t *buf, size_t len)
{
    if (lseek(fd, (off_t)pos, SEEK_SET) < 0) {
        return -1;
    }
    return (int)read(fd, buf, len);
}

// Completa o buffer de leitura, sem passar do fim do áudio.
//
// O que sobrou vai para o começo do buffer, deslocado de 0 a 3 bytes para que
// a próxima leitura caia num endereço alinhado como a posição no arquivo. Assim
// o driver do cartão lê direto no buffer, sem alocar memória: com o sinal do
// fone fraco, a fila do Bluetooth pode esgotar a memória.
static mp3_result_t refill(mp3_stream_t *s)
{
    size_t rest = s->in_len - s->in_pos;
    uint32_t first = s->in_file_pos + (uint32_t)s->in_pos;  // primeiro byte ainda não usado
    size_t pad = first % 4;
    if (s->in_pos != pad) {
        memmove(s->in + pad, s->in + s->in_pos, rest);
        s->in_pos = pad;
        s->in_len = pad + rest;
        s->in_file_pos = first - (uint32_t)pad;
    }
    uint32_t file_pos = s->in_file_pos + (uint32_t)s->in_len;
    while (s->in_len < MP3_IN_BUF && !s->eof) {
        size_t want = MP3_IN_BUF - s->in_len;
        uint32_t left = file_pos < s->info.data_end ? s->info.data_end - file_pos : 0;
        if (want > left) {
            want = left;
        }
        if (want == 0) {
            s->eof = true;
            break;
        }
        ssize_t n = read(s->fd, s->in + s->in_len, want);
        if (n < 0) {
            return MP3_ERR_IO;
        }
        if (n == 0) {
            s->eof = true;
            break;
        }
        s->in_len += (size_t)n;
        file_pos += (uint32_t)n;
    }
    return MP3_OK;
}

static mp3_result_t seek_to(mp3_stream_t *s, uint32_t pos)
{
    if (lseek(s->fd, (off_t)pos, SEEK_SET) < 0) {
        return MP3_ERR_IO;
    }
    s->in_len = 0;
    s->in_pos = 0;
    s->in_file_pos = pos;
    s->eof = false;
    s->junk = 0;
    mp3dec_init(&s->dec);
    return refill(s);
}

// Pula as etiquetas ID3 (nome, artista, capa...), que não são áudio.
static mp3_result_t find_audio_bounds(mp3_stream_t *s)
{
    off_t size = lseek(s->fd, 0, SEEK_END);
    if (size < 0) {
        return MP3_ERR_IO;
    }
    s->info.file_size = (uint32_t)size;
    s->info.data_start = 0;
    s->info.data_end = (uint32_t)size;

    uint8_t hdr[10];
    for (int i = 0; i < MAX_ID3; i++) {
        if (read_at(s->fd, s->info.data_start, hdr, sizeof(hdr)) != (int)sizeof(hdr) ||
            memcmp(hdr, "ID3", 3) != 0) {
            break;
        }
        uint32_t tag = ((uint32_t)(hdr[6] & 0x7f) << 21) | ((uint32_t)(hdr[7] & 0x7f) << 14) |
                       ((uint32_t)(hdr[8] & 0x7f) << 7) | (hdr[9] & 0x7f);
        s->info.data_start += 10 + tag + ((hdr[5] & 0x10) ? 10 : 0);  // + rodapé, se houver
    }
    if (s->info.data_end >= s->info.data_start + 128 &&
        read_at(s->fd, s->info.data_end - 128, hdr, 3) == 3 && memcmp(hdr, "TAG", 3) == 0) {
        s->info.data_end -= 128;  // ID3v1 no fim
    }
    return s->info.data_start < s->info.data_end ? MP3_OK : MP3_ERR_FORMAT;
}

// Lê o primeiro quadro: taxa, canais e, se houver, o cabeçalho Xing/VBRI
// com o total de quadros (para a duração de arquivos com taxa variável).
static mp3_result_t read_format(mp3_stream_t *s)
{
    mp3_result_t r = seek_to(s, s->info.data_start);
    if (r != MP3_OK) {
        return r;
    }

    mp3dec_frame_info_t fi = {0};
    int spf = 0;  // amostras por quadro
    for (;;) {
        if (!s->eof && s->in_len - s->in_pos < REFILL_AT) {
            r = refill(s);
            if (r != MP3_OK) {
                return r;
            }
        }
        int avail = (int)(s->in_len - s->in_pos);
        if (avail <= 0) {
            return MP3_ERR_FORMAT;
        }
        spf = mp3dec_decode_frame(&s->dec, s->in + s->in_pos, avail, NULL, &fi);
        if (spf > 0) {
            break;
        }
        if (fi.frame_bytes == 0) {
            if (s->eof) {
                return MP3_ERR_FORMAT;
            }
            s->in_pos++;  // sem progresso: pula um byte
            fi.frame_bytes = 1;
        } else {
            s->in_pos += (size_t)fi.frame_bytes;
        }
        s->junk += (uint32_t)fi.frame_bytes;
        if (s->junk > MAX_JUNK) {
            return MP3_ERR_FORMAT;
        }
    }
    if (fi.layer != 3 || fi.hz <= 0) {
        return MP3_ERR_FORMAT;  // MP1 ou MP2: só MP3 é aceito
    }

    const uint8_t *f = s->in + s->in_pos + fi.frame_offset;
    int flen = fi.frame_bytes - fi.frame_offset;
    bool mpeg1 = (f[1] & 0x08) != 0;
    bool mono = (f[3] & 0xC0) == 0xC0;
    int xo = 4 + (mpeg1 ? (mono ? 17 : 32) : (mono ? 9 : 17));  // depois da side info
    uint32_t total_frames = 0;
    if (xo + 12 <= flen && (memcmp(f + xo, "Xing", 4) == 0 || memcmp(f + xo, "Info", 4) == 0)) {
        if (be32(f + xo + 4) & 1) {
            total_frames = be32(f + xo + 8);
        }
        s->info.vbr = memcmp(f + xo, "Xing", 4) == 0;
    } else if (36 + 18 <= flen && memcmp(f + 36, "VBRI", 4) == 0) {
        total_frames = be32(f + 36 + 14);
        s->info.vbr = true;
    }

    s->info.sample_rate = (uint32_t)fi.hz;
    s->info.channels = (uint8_t)fi.channels;
    s->info.bitrate_kbps = (uint16_t)fi.bitrate_kbps;
    uint32_t data_bytes = s->info.data_end - s->info.data_start;
    if (total_frames > 0) {
        s->info.duration_ms = (uint32_t)((uint64_t)total_frames * (uint32_t)spf * 1000 / (uint32_t)fi.hz);
        if (s->info.duration_ms > 0) {
            s->info.bitrate_kbps = (uint16_t)((uint64_t)data_bytes * 8 / s->info.duration_ms);
        }
    } else if (fi.bitrate_kbps > 0) {
        s->info.duration_ms = (uint32_t)((uint64_t)data_bytes * 8 / (uint32_t)fi.bitrate_kbps);
    }
    return MP3_OK;
}

void mp3_stream_init(mp3_stream_t *s)
{
    memset(s, 0, sizeof(*s));
    s->fd = -1;  // 0 é o terminal: nunca fechar por engano
}

mp3_result_t mp3_stream_open(mp3_stream_t *s, const char *path, uint32_t offset, uint8_t *in_buf)
{
    mp3_stream_close(s);
    mp3_stream_init(s);
    s->in = in_buf;
    s->fd = open(path, O_RDONLY);
    if (s->fd < 0) {
        return MP3_ERR_IO;
    }

    mp3_result_t r = find_audio_bounds(s);
    if (r == MP3_OK) {
        r = read_format(s);
    }
    if (r != MP3_OK) {
        mp3_stream_close(s);
        return r;
    }

    // Começa do início do áudio ou continua de onde parou.
    uint32_t start = s->info.data_start;
    if (offset > s->info.data_start && offset < s->info.data_end) {
        start = offset;
        uint32_t data_bytes = s->info.data_end - s->info.data_start;
        s->start_ms = (uint32_t)((uint64_t)(offset - s->info.data_start) * s->info.duration_ms / data_bytes);
    }
    r = seek_to(s, start);
    if (r != MP3_OK) {
        mp3_stream_close(s);
        return r;
    }
    s->frame_offset = start;
    s->pcm_rate = s->info.sample_rate;
    s->phase = 2 * MP3_OUT_RATE;  // a primeira leitura busca duas amostras
    return MP3_OK;
}

static mp3_result_t finish(const mp3_stream_t *s)
{
    return s->frames > 0 ? MP3_END : MP3_ERR_FORMAT;
}

// Decodifica o próximo quadro de áudio para s->pcm.
static mp3_result_t decode_next(mp3_stream_t *s)
{
    for (;;) {
        if (!s->eof && s->in_len - s->in_pos < REFILL_AT) {
            mp3_result_t r = refill(s);
            if (r != MP3_OK) {
                return r;
            }
        }
        int avail = (int)(s->in_len - s->in_pos);
        if (avail <= 0) {
            return finish(s);
        }

        mp3dec_frame_info_t fi = {0};
        int samples = mp3dec_decode_frame(&s->dec, s->in + s->in_pos, avail, s->pcm, &fi);
        if (fi.frame_bytes == 0) {
            // Faltam bytes para um quadro inteiro.
            if (s->eof) {
                return finish(s);
            }
            size_t had = s->in_len - s->in_pos;
            mp3_result_t r = refill(s);
            if (r != MP3_OK) {
                return r;
            }
            if (s->in_len - s->in_pos <= had) {
                s->in_pos++;  // sem progresso: pula um byte
                s->junk++;
            }
            continue;
        }

        uint32_t frame_pos = s->in_file_pos + (uint32_t)s->in_pos + (uint32_t)fi.frame_offset;
        s->in_pos += (size_t)fi.frame_bytes;
        if (samples <= 0) {
            // Dados que não são áudio (etiqueta, lixo ou quadro incompleto).
            s->junk += (uint32_t)fi.frame_bytes;
            if (s->junk > MAX_JUNK) {
                return MP3_ERR_FORMAT;
            }
            continue;
        }

        s->junk = 0;
        s->frames++;
        s->frame_offset = frame_pos;
        s->pcm_channels = fi.channels;
        s->pcm_count = samples * fi.channels;
        s->pcm_pos = 0;
        if (fi.hz > 0) {
            s->pcm_rate = (uint32_t)fi.hz;
        }
        return MP3_OK;
    }
}

int mp3_stream_read(mp3_stream_t *s, int16_t *out, int max_frames, mp3_result_t *result)
{
    *result = MP3_OK;
    int n = 0;
    while (n < max_frames) {
        // Avança na entrada até a posição da próxima amostra de saída. A conta
        // é exata (em 1/44100 de amostra), então a música não desafina com o tempo.
        while (s->phase >= MP3_OUT_RATE) {
            if (s->pcm_pos >= s->pcm_count) {
                mp3_result_t r = decode_next(s);
                if (r != MP3_OK) {
                    *result = r;
                    s->out_frames += (uint64_t)n;
                    return n;
                }
            }
            s->a[0] = s->b[0];
            s->a[1] = s->b[1];
            s->b[0] = s->pcm[s->pcm_pos++];
            s->b[1] = (s->pcm_channels == 2) ? s->pcm[s->pcm_pos++] : s->b[0];  // mono: os dois lados
            s->phase -= MP3_OUT_RATE;
        }
        // Interpolação linear entre a e b (em 44,1 kHz, fica exatamente em a).
        int32_t frac = (int32_t)((s->phase * FRAC_MUL) >> 16);  // 0 a 32767
        out[2 * n] = (int16_t)(s->a[0] + (((int32_t)(s->b[0] - s->a[0]) * frac) >> 15));
        out[2 * n + 1] = (int16_t)(s->a[1] + (((int32_t)(s->b[1] - s->a[1]) * frac) >> 15));
        s->phase += s->pcm_rate;
        n++;
    }
    s->out_frames += (uint64_t)n;
    return n;
}

uint32_t mp3_stream_position_ms(const mp3_stream_t *s)
{
    return s->start_ms + (uint32_t)(s->out_frames * 1000 / MP3_OUT_RATE);
}

void mp3_stream_close(mp3_stream_t *s)
{
    if (s->fd >= 0) {
        close(s->fd);
        s->fd = -1;
    }
}
