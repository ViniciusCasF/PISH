// Player de música (Parte 2).
// Documentação oficial: docs/hardware/README.md, Parte 2.
//
// Como funciona:
// - A tarefa "player" (núcleo 1) recebe os comandos por uma fila, lê e
//   decodifica o MP3 em blocos de 256 amostras e escreve no buffer circular.
// - O Bluetooth (núcleo 0) chama player_source() quando precisa de áudio e lê
//   do buffer. Se o buffer esvaziar tocando, conta um engasgo (underrun).
// - Quando o buffer enche, a tarefa espera 10 ms pela fila de comandos, então
//   um comando nunca espera a decodificação.
// - Modo rádio: com o sinal bom, nada muda (o buffer fica cheio e nada se
//   perde). Só quando o Bluetooth fica 300 ms sem ler é que a tarefa passa a
//   descartar o áudio no ritmo do relógio, até o Bluetooth voltar a ler.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"
#include "sdkconfig.h"

#include "bt_audio.h"
#include "mp3_stream.h"
#include "pcm_ring.h"
#include "player.h"
#include "storage.h"

#if defined(CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ) && CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ < 240
#error "Apague o arquivo firmware/sdkconfig e compile de novo: a CPU precisa estar em 240 MHz (sdkconfig.defaults)."
#endif

static const char *TAG = "player";

#define RING_SIZE        (16 * 1024)   // cerca de 93 ms de áudio; o decodificador repõe 6 vezes mais rápido
#define CHUNK_FRAMES     256           // amostras estéreo por bloco
#define TASK_STACK       (24 * 1024)   // o minimp3 usa uns 16 KB por quadro
#define TASK_PRIORITY    5
#define TASK_CORE        1             // o Bluetooth fica no núcleo 0
#define QUEUE_LEN        8
#define SAVE_EVERY_MS    10000         // grava a posição na NVS
#define PREV_RESTART_MS  3000          // "anterior" depois disso volta ao começo
#define DEFAULT_VOLUME   70
#define BYTES_PER_MS     (MP3_OUT_RATE * 4 / 1000)
// Modo rádio: tempo sem o Bluetooth ler até a música passar a seguir o relógio.
// O ESP-IDF lê a cada 30 ms; 300 ms sem ler é queda de sinal, não um atraso.
#define RADIO_STALL_MS   300

#define NVS_NAMESPACE    "player"
#define NVS_KEY_PATH     "path"
#define NVS_KEY_OFFSET   "offset"
#define NVS_KEY_VOLUME   "volume"
#define NVS_KEY_PLAYLIST "playlist"

#define ALL_PLAYLIST     "Todas as músicas"   // a primeira playlist: o cartão inteiro

typedef enum {
    CMD_PLAY,
    CMD_PAUSE,
    CMD_TOGGLE,
    CMD_STOP,
    CMD_NEXT,
    CMD_PREV,
    CMD_LOAD,
    CMD_INFO,
    CMD_PLAY_LIST,
    CMD_SLEEP,
} cmd_type_t;

typedef struct {
    cmd_type_t type;
    int index;           // música (CMD_PLAY, CMD_INFO) ou playlist (CMD_PLAY_LIST)
    int pos;             // CMD_PLAY_LIST: música da playlist por onde começar (-1 = a primeira)
    bool shuffle;        // CMD_PLAY_LIST: ordem aleatória
    uint32_t decode_ms;
    player_file_info_t *info;
} cmd_t;

// Playlist: uma pasta do cartão (ou o cartão inteiro, na primeira).
typedef struct {
    char *name;          // caminho da pasta, sem o /sdcard
    int *items;          // índices em s_tracks, na ordem natural
    size_t count;
} playlist_t;

static TaskHandle_t s_task;
static QueueHandle_t s_cmds;
static SemaphoreHandle_t s_lock;   // lista de músicas e dados do status
static SemaphoreHandle_t s_done;   // fim de um comando que espera resposta
static esp_err_t s_cmd_result;

static mp3_stream_t s_stream;
static uint8_t *s_in_buf;
static pcm_ring_t s_ring;

static int16_t s_chunk[CHUNK_FRAMES * 2];
static size_t s_chunk_len;          // bytes no bloco
static size_t s_chunk_pos;          // bytes já escritos no buffer
static mp3_result_t s_chunk_result; // motivo de o bloco ter vindo incompleto

// Protegidos por s_lock.
static char **s_tracks;
static size_t s_track_count;
static int s_current = -1;
static char s_name[96];
static mp3_info_t s_info;
static playlist_t *s_playlists;
static size_t s_playlist_count;
// Fila em reprodução: as músicas da playlist escolhida, em ordem ou embaralhadas.
static int *s_queue;
static size_t s_queue_len;
static int s_queue_pos = -1;
static int s_playlist;
static bool s_shuffle;

static volatile player_state_t s_state = PLAYER_STOPPED;
static volatile bool s_draining;    // fim da lista: esperando o buffer esvaziar
static volatile bool s_primed;      // o buffer já encheu desde o início da música
static volatile uint32_t s_pos_ms;  // posição da decodificação
static volatile uint32_t s_underruns;
static volatile int s_volume = DEFAULT_VOLUME;
static volatile int32_t s_gain;     // volume em Q15

// Modo rádio: se o sinal cai, a música segue o relógio e o trecho que o fone
// não recebeu é descartado; quando o sinal volta, a música está onde estaria
// se nada tivesse acontecido. Com o sinal bom, nada é descartado.
static volatile bool s_radio = true;
static volatile bool s_bt_reading;       // o Bluetooth leu áudio desde o início ou a retomada
static volatile uint32_t s_last_read_ms; // quando o Bluetooth leu áudio pela última vez
static volatile uint32_t s_buffer_min;   // menor nível do buffer desde a última consulta, em bytes
static bool s_skipping;                  // sem sinal: descartando o áudio no ritmo do relógio
static uint32_t s_skip_start_ms;
static uint64_t s_skipped;               // bytes descartados nesta queda de sinal
static volatile uint64_t s_dropped;      // total de bytes descartados sem sinal

static bool s_open;                 // há um arquivo aberto
static volatile bool s_sleeping;    // memória liberada para o modo de download
static bool s_sleep_requested;      // a tarefa dorme ao voltar ao laço principal
static uint32_t s_resume_offset;    // de onde continuar a última música
static char s_saved_path[STORAGE_PATH_MAX];
static char s_saved_playlist[STORAGE_PATH_MAX];
static TickType_t s_last_save;
static TickType_t s_last_yield;

static void lock(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void unlock(void)
{
    xSemaphoreGive(s_lock);
}

static const char *short_name(const char *path)
{
    size_t len = strlen(STORAGE_MOUNT_POINT);
    if (strncmp(path, STORAGE_MOUNT_POINT, len) == 0 && path[len] == '/') {
        return path + len + 1;
    }
    return path;
}

static void format_time(uint32_t ms, char *out, size_t size)
{
    uint32_t s = ms / 1000;
    snprintf(out, size, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

// ---------------------------------------------------------------------------
// Volume e posição salvos na NVS
// ---------------------------------------------------------------------------

static void apply_volume_setting(int volume)
{
    if (volume < 0) {
        volume = 0;
    } else if (volume > 100) {
        volume = 100;
    }
    s_volume = volume;
    s_gain = (int32_t)(volume * volume * 32768 / 10000);  // curva quadrática, mais natural ao ouvido
}

static void load_settings(void)
{
    apply_volume_setting(DEFAULT_VOLUME);
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return;
    }
    uint8_t volume;
    if (nvs_get_u8(h, NVS_KEY_VOLUME, &volume) == ESP_OK) {
        apply_volume_setting(volume);
    }
    size_t len = sizeof(s_saved_path);
    if (nvs_get_str(h, NVS_KEY_PATH, s_saved_path, &len) != ESP_OK) {
        s_saved_path[0] = '\0';
    }
    len = sizeof(s_saved_playlist);
    if (nvs_get_str(h, NVS_KEY_PLAYLIST, s_saved_playlist, &len) != ESP_OK) {
        s_saved_playlist[0] = '\0';
    }
    uint32_t offset;
    if (nvs_get_u32(h, NVS_KEY_OFFSET, &offset) == ESP_OK) {
        s_resume_offset = offset;
    }
    nvs_close(h);
}

static void save_volume(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, NVS_KEY_VOLUME, (uint8_t)s_volume);
        nvs_commit(h);
        nvs_close(h);
    }
}

// Grava a música atual e a posição no arquivo, para continuar depois.
static void save_position(uint32_t offset)
{
    s_last_save = xTaskGetTickCount();
    lock();
    if (s_current < 0 || (size_t)s_current >= s_track_count) {
        unlock();
        return;
    }
    snprintf(s_saved_path, sizeof(s_saved_path), "%s", s_tracks[s_current]);
    if (s_playlist >= 0 && (size_t)s_playlist < s_playlist_count) {
        snprintf(s_saved_playlist, sizeof(s_saved_playlist), "%s", s_playlists[s_playlist].name);
    }
    unlock();

    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, NVS_KEY_PATH, s_saved_path);
        nvs_set_str(h, NVS_KEY_PLAYLIST, s_saved_playlist);
        nvs_set_u32(h, NVS_KEY_OFFSET, offset);
        nvs_commit(h);
        nvs_close(h);
    }
}

// ---------------------------------------------------------------------------
// Fonte de áudio do Bluetooth (roda na tarefa do Bluetooth)
// ---------------------------------------------------------------------------

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static int32_t player_source(uint8_t *buf, int32_t len)
{
    size_t want = (size_t)len & ~(size_t)3;  // amostras estéreo inteiras
    size_t n = pcm_ring_read(&s_ring, buf, want);
    if (n > 0) {
        s_last_read_ms = now_ms();
        s_bt_reading = true;
    }
    size_t left = pcm_ring_used(&s_ring);
    if (left < s_buffer_min) {
        s_buffer_min = (uint32_t)left;
    }
    if (n < want && s_state == PLAYER_PLAYING && s_primed && !s_draining) {
        s_underruns++;
    }
    return (int32_t)n;
}

// ---------------------------------------------------------------------------
// Tarefa do player
// ---------------------------------------------------------------------------

static void handle_cmd(const cmd_t *cmd);

static void wait_cmd(uint32_t ms)
{
    cmd_t cmd;
    if (xQueueReceive(s_cmds, &cmd, pdMS_TO_TICKS(ms)) == pdTRUE) {
        handle_cmd(&cmd);
    }
    s_last_yield = xTaskGetTickCount();
}

// Cede o núcleo de vez em quando, para o vigia de tarefas (watchdog) não
// reclamar quando a decodificação fica muito tempo sem esperar.
static void yield_if_busy(void)
{
    if (xTaskGetTickCount() - s_last_yield >= pdMS_TO_TICKS(200)) {
        vTaskDelay(1);
        s_last_yield = xTaskGetTickCount();
    }
}

// Desarma o modo rádio. Ele volta a valer quando o Bluetooth ler o próximo
// áudio, para o começo da música (ou a retomada) nunca ser descartado.
static void radio_disarm(void)
{
    s_skipping = false;
    s_bt_reading = false;
}

// O modo rádio está valendo e o Bluetooth parou de ler (sinal perdido).
static bool radio_stalled(void)
{
    return s_radio && s_bt_reading && now_ms() - s_last_read_ms >= RADIO_STALL_MS;
}

static void reset_chunk(void)
{
    s_chunk_len = 0;
    s_chunk_pos = 0;
    s_chunk_result = MP3_OK;
}

static void close_track(void)
{
    mp3_stream_close(&s_stream);
    s_open = false;
    reset_chunk();
}

static void stop_playback(void)
{
    close_track();
    pcm_ring_reset(&s_ring);
    s_primed = false;
    s_draining = false;
    s_state = PLAYER_STOPPED;
    s_pos_ms = 0;
    radio_disarm();
    if (bt_audio_get_source() == player_source) {
        bt_audio_stop();
    }
}

// ---------------------------------------------------------------------------
// Playlists: o cartão inteiro e cada pasta com músicas
// ---------------------------------------------------------------------------

static void free_playlists(playlist_t *lists, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        free(lists[i].name);
        free(lists[i].items);
    }
    free(lists);
}

static bool add_item(playlist_t *pl, int track)
{
    int *items = realloc(pl->items, (pl->count + 1) * sizeof(int));
    if (items == NULL) {
        return false;
    }
    items[pl->count++] = track;
    pl->items = items;
    return true;
}

static int compare_playlists(const void *a, const void *b)
{
    return strcasecmp(((const playlist_t *)a)->name, ((const playlist_t *)b)->name);
}

// Monta as playlists a partir da lista de músicas (já em ordem natural):
// a primeira tem todas; depois, uma por pasta, na ordem em que aparecem.
static esp_err_t build_playlists(char **tracks, size_t count, playlist_t **out, size_t *out_count)
{
    *out = NULL;
    *out_count = 0;
    if (count == 0) {
        return ESP_OK;
    }
    size_t n = 0;
    playlist_t *lists = calloc(1, sizeof(playlist_t));
    if (lists == NULL || (lists[0].name = strdup(ALL_PLAYLIST)) == NULL) {
        free(lists);
        return ESP_ERR_NO_MEM;
    }
    n = 1;
    for (size_t t = 0; t < count; t++) {
        if (!add_item(&lists[0], (int)t)) {
            free_playlists(lists, n);
            return ESP_ERR_NO_MEM;
        }
        const char *rel = short_name(tracks[t]);
        const char *slash = strrchr(rel, '/');
        if (slash == NULL) {
            continue;  // música solta na raiz: só na primeira playlist
        }
        size_t dir_len = (size_t)(slash - rel);
        size_t p = 1;
        while (p < n && !(strlen(lists[p].name) == dir_len && strncmp(lists[p].name, rel, dir_len) == 0)) {
            p++;
        }
        if (p == n) {
            playlist_t *grown = realloc(lists, (n + 1) * sizeof(playlist_t));
            if (grown == NULL) {
                free_playlists(lists, n);
                return ESP_ERR_NO_MEM;
            }
            lists = grown;
            memset(&lists[n], 0, sizeof(playlist_t));
            lists[n].name = strndup(rel, dir_len);
            if (lists[n].name == NULL) {
                free_playlists(lists, n);
                return ESP_ERR_NO_MEM;
            }
            n++;
        }
        if (!add_item(&lists[p], (int)t)) {
            free_playlists(lists, n);
            return ESP_ERR_NO_MEM;
        }
    }
    // As pastas em ordem alfabética, depois de "Todas as músicas".
    qsort(&lists[1], n - 1, sizeof(playlist_t), compare_playlists);
    *out = lists;
    *out_count = n;
    return ESP_OK;
}

// Monta a fila com a playlist "pl". Em ordem, a fila começa na música "start"
// (posição na playlist; -1 = a primeira). Em ordem aleatória, a música
// "start" vem primeiro e o resto é embaralhado. Devolve a posição na fila
// por onde começar. Chamar com s_lock.
static int set_queue(int pl, int start, bool shuffle)
{
    if (pl < 0 || (size_t)pl >= s_playlist_count) {
        pl = 0;
    }
    const playlist_t *list = &s_playlists[pl];
    s_playlist = pl;
    s_shuffle = shuffle;
    s_queue_len = list->count;
    memcpy(s_queue, list->items, list->count * sizeof(int));
    if (start < 0 || (size_t)start >= list->count) {
        start = shuffle ? -1 : 0;
    }
    if (!shuffle) {
        s_queue_pos = start;
        return start;
    }
    size_t first = 0;
    if (start >= 0) {
        int tmp = s_queue[0];
        s_queue[0] = s_queue[start];
        s_queue[start] = tmp;
        first = 1;  // a escolhida fica em primeiro
    }
    for (size_t i = s_queue_len; i > first + 1; i--) {
        size_t j = first + esp_random() % (i - first);
        int tmp = s_queue[i - 1];
        s_queue[i - 1] = s_queue[j];
        s_queue[j] = tmp;
    }
    s_queue_pos = 0;
    return 0;
}

static void clear_tracks(void)
{
    lock();
    char **old = s_tracks;
    size_t count = s_track_count;
    playlist_t *old_lists = s_playlists;
    size_t old_lists_count = s_playlist_count;
    s_tracks = NULL;
    s_track_count = 0;
    s_playlists = NULL;
    s_playlist_count = 0;
    s_queue_len = 0;
    s_queue_pos = -1;
    s_playlist = 0;
    s_current = -1;
    s_name[0] = '\0';
    unlock();
    storage_free_tracks(old, count);
    free_playlists(old_lists, old_lists_count);
}

static void card_removed(void)
{
    ESP_LOGE(TAG, "O cartão parou de responder (foi removido?). Recoloque e rode: rescan");
    stop_playback();
    clear_tracks();
    storage_unmount();
}

// Abre a música da posição "index" da fila (ou a próxima que abrir). Com
// wrap, volta ao começo da fila depois da última. Com flush, descarta o
// áudio do buffer.
static bool start_track(int index, uint32_t offset, bool flush, bool wrap)
{
    char path[STORAGE_PATH_MAX];
    size_t count = s_queue_len;

    for (size_t tries = 0; tries < count; tries++) {
        int i = index + (int)tries;
        if (i >= (int)count) {
            if (!wrap) {
                break;
            }
            i %= (int)count;
        }
        lock();
        int track = s_queue[i];
        snprintf(path, sizeof(path), "%s", s_tracks[track]);
        unlock();

        close_track();
        mp3_result_t r = mp3_stream_open(&s_stream, path, tries == 0 ? offset : 0, s_in_buf);
        if (r == MP3_OK) {
            if (flush) {
                pcm_ring_reset(&s_ring);
                s_primed = false;
                radio_disarm();
            }
            s_open = true;
            s_pos_ms = mp3_stream_position_ms(&s_stream);
            lock();
            s_current = track;
            s_queue_pos = i;
            s_info = s_stream.info;
            snprintf(s_name, sizeof(s_name), "%s", short_name(path));
            unlock();

            char dur[16];
            format_time(s_info.duration_ms, dur, sizeof(dur));
            ESP_LOGI(TAG, "Tocando %d/%u: %s (%s, %lu Hz, %s, %u kbps%s)", i + 1, (unsigned)count,
                     s_name, dur, (unsigned long)s_info.sample_rate,
                     s_info.channels == 1 ? "mono" : "estéreo", (unsigned)s_info.bitrate_kbps,
                     s_info.vbr ? " VBR" : "");
            save_position(s_stream.frame_offset);
            return true;
        }
        if (r == MP3_ERR_IO && !storage_card_ok()) {
            card_removed();
            return false;
        }
        ESP_LOGW(TAG, "Pulando %s: %s.", short_name(path),
                 r == MP3_ERR_FORMAT ? "não é um MP3 válido" : "erro de leitura");
    }
    return false;
}

static void begin_playback(int index, uint32_t offset)
{
    s_draining = false;
    if (!start_track(index, offset, true, true)) {
        if (s_track_count > 0) {
            ESP_LOGE(TAG, "Nenhuma música da lista pôde ser aberta.");
        }
        stop_playback();
        return;
    }
    s_state = PLAYER_PLAYING;
    bt_audio_set_source(player_source);
    if (bt_audio_start() != ESP_OK) {
        ESP_LOGW(TAG, "O Bluetooth está desligado: a música não vai sair no fone.");
    } else if (bt_audio_get_state() != BT_AUDIO_STATE_CONNECTED &&
               bt_audio_get_state() != BT_AUDIO_STATE_STREAMING) {
        ESP_LOGI(TAG, "O som começa quando o fone conectar.");
    }
}

static void resume_playback(void)
{
    s_state = PLAYER_PLAYING;
    bt_audio_set_source(player_source);
    bt_audio_start();
    ESP_LOGI(TAG, "Continuando.");
}

static void pause_playback(void)
{
    s_state = PLAYER_PAUSED;
    radio_disarm();
    bt_audio_stop();  // o fone recebe silêncio na hora; o buffer guarda o resto
    save_position(s_stream.frame_offset);
    char pos[16];
    format_time(s_pos_ms, pos, sizeof(pos));
    ESP_LOGI(TAG, "Pausado em %s.", pos);
}

// Fim da música atual (ou erro nela).
static void on_track_end(mp3_result_t result)
{
    int next = s_queue_pos + 1;
    close_track();

    if (result == MP3_ERR_IO && !storage_card_ok()) {
        card_removed();
        return;
    }
    if (result != MP3_END) {
        lock();
        ESP_LOGW(TAG, "%s parou no meio: %s. Indo para a próxima.", s_name,
                 result == MP3_ERR_FORMAT ? "arquivo com defeito" : "erro de leitura");
        unlock();
    }
    if (!start_track(next, 0, false, false)) {
        if (s_state != PLAYER_STOPPED) {
            s_draining = true;  // acabou a lista: toca o que falta no buffer
        }
    }
}

// O buffer esvaziou depois da última música.
static void finish_playlist(void)
{
    ESP_LOGI(TAG, "Fim da lista.");
    stop_playback();
    lock();
    s_queue_pos = s_queue_len > 0 ? 0 : -1;
    s_current = s_queue_len > 0 ? s_queue[0] : -1;
    unlock();
    s_resume_offset = 0;
    save_position(0);
}

static void apply_gain(int16_t *pcm, int samples)
{
    int32_t gain = s_gain;
    if (gain >= 32768) {
        return;
    }
    for (int i = 0; i < samples; i++) {
        pcm[i] = (int16_t)((pcm[i] * gain) >> 15);
    }
}

static void fill_chunk(void)
{
    mp3_result_t result;
    int n = mp3_stream_read(&s_stream, s_chunk, CHUNK_FRAMES, &result);
    apply_gain(s_chunk, n * 2);
    s_chunk_len = (size_t)n * 4;
    s_chunk_pos = 0;
    s_chunk_result = result;
    s_pos_ms = mp3_stream_position_ms(&s_stream);
}

static void play_step(void)
{
    if (s_draining) {
        // Fim da lista: toca o que falta no buffer. No modo rádio, sem sinal,
        // a lista acaba mesmo que o fone não tenha recebido tudo.
        if (pcm_ring_used(&s_ring) == 0 || radio_stalled()) {
            finish_playlist();
        } else {
            wait_cmd(20);
        }
        return;
    }
    if (s_chunk_pos >= s_chunk_len) {
        if (s_chunk_result != MP3_OK) {
            on_track_end(s_chunk_result);
        } else {
            fill_chunk();
        }
        yield_if_busy();
        return;
    }

    size_t written = pcm_ring_write(&s_ring, (const uint8_t *)s_chunk + s_chunk_pos,
                                    s_chunk_len - s_chunk_pos);
    s_chunk_pos += written;
    if (written > 0) {
        s_skipping = false;  // o Bluetooth está lendo
    }
    if (pcm_ring_used(&s_ring) >= RING_SIZE / 2) {
        s_primed = true;
    }
    if (s_chunk_pos < s_chunk_len) {
        // Buffer cheio. O normal é esperar o Bluetooth consumir; nada se perde.
        // No modo rádio, se ele não lê há 300 ms, o sinal caiu: a música passa
        // a seguir o relógio, contado desde a última leitura.
        if (!radio_stalled()) {
            s_skipping = false;
        } else if (!s_skipping) {
            s_skipping = true;
            s_skip_start_ms = s_last_read_ms;
            s_skipped = 0;
        }
        if (s_skipping && s_skipped < (uint64_t)(now_ms() - s_skip_start_ms) * BYTES_PER_MS) {
            size_t rest = s_chunk_len - s_chunk_pos;
            s_skipped += rest;
            s_dropped += rest;
            s_chunk_pos = s_chunk_len;
        } else {
            wait_cmd(10);
        }
    }
    if (s_state == PLAYER_PLAYING && s_open &&
        xTaskGetTickCount() - s_last_save >= pdMS_TO_TICKS(SAVE_EVERY_MS)) {
        save_position(s_stream.frame_offset);
    }
}

static esp_err_t load_tracks(void)
{
    if (s_state != PLAYER_STOPPED) {
        s_resume_offset = s_stream.frame_offset;  // continua dali depois da nova lista
        save_position(s_resume_offset);
    }
    stop_playback();

    if (!storage_is_mounted()) {
        esp_err_t err = storage_mount();
        if (err != ESP_OK) {
            clear_tracks();
            return err;
        }
    }
    char **list = NULL;
    size_t count = 0;
    esp_err_t err = storage_find_tracks(&list, &count);
    if (err != ESP_OK) {
        return err;
    }

    playlist_t *lists = NULL;
    size_t lists_count = 0;
    err = build_playlists(list, count, &lists, &lists_count);
    if (err != ESP_OK) {
        storage_free_tracks(list, count);
        return err;
    }

    lock();
    char **old = s_tracks;
    size_t old_count = s_track_count;
    playlist_t *old_lists = s_playlists;
    size_t old_lists_count = s_playlist_count;
    s_tracks = list;
    s_track_count = count;
    s_playlists = lists;
    s_playlist_count = lists_count;
    s_current = -1;
    s_queue_len = 0;
    s_queue_pos = -1;
    s_name[0] = '\0';
    // Continua de onde parou, se a última música ainda estiver no cartão: na
    // mesma playlist, se ela ainda existir; senão, em todas as músicas.
    bool found = false;
    int pl = 0;
    for (size_t p = 0; p < lists_count; p++) {
        if (strcmp(lists[p].name, s_saved_playlist) == 0) {
            pl = (int)p;
            break;
        }
    }
    for (int attempt = 0; attempt < 2 && !found && lists_count > 0; attempt++) {
        if (attempt == 1) {
            pl = 0;
        }
        for (size_t i = 0; i < lists[pl].count; i++) {
            if (strcmp(list[lists[pl].items[i]], s_saved_path) == 0) {
                set_queue(pl, (int)i, false);
                found = true;
                break;
            }
        }
    }
    if (!found && lists_count > 0) {
        set_queue(0, 0, false);
    }
    if (s_queue_pos >= 0) {
        s_current = s_queue[s_queue_pos];
    }
    unlock();
    storage_free_tracks(old, old_count);
    free_playlists(old_lists, old_lists_count);
    if (!found) {
        s_resume_offset = 0;
    }

    ESP_LOGI(TAG, "%u músicas no cartão, em %u playlists (contando \"%s\").", (unsigned)count,
             (unsigned)lists_count, ALL_PLAYLIST);
    if (found) {
        ESP_LOGI(TAG, "Última música: %s. O play continua de onde parou.", short_name(s_saved_path));
    }
    return ESP_OK;
}

static esp_err_t analyze(int index, uint32_t decode_ms, player_file_info_t *out)
{
    if (s_state != PLAYER_STOPPED) {
        return ESP_ERR_INVALID_STATE;
    }
    if (index < 0 || (size_t)index >= s_track_count) {
        return ESP_ERR_NOT_FOUND;
    }
    char path[STORAGE_PATH_MAX];
    lock();
    snprintf(path, sizeof(path), "%s", s_tracks[index]);
    unlock();

    mp3_result_t r = mp3_stream_open(&s_stream, path, 0, s_in_buf);
    if (r != MP3_OK) {
        return r == MP3_ERR_FORMAT ? ESP_ERR_INVALID_RESPONSE : ESP_FAIL;
    }
    memset(out, 0, sizeof(*out));
    out->sample_rate = s_stream.info.sample_rate;
    out->channels = s_stream.info.channels;
    out->bitrate_kbps = s_stream.info.bitrate_kbps;
    out->vbr = s_stream.info.vbr;
    out->duration_ms = s_stream.info.duration_ms;

    uint64_t target = decode_ms == 0 ? UINT64_MAX : (uint64_t)decode_ms * MP3_OUT_RATE / 1000;
    uint64_t total = 0;
    int64_t start = esp_timer_get_time();
    for (;;) {
        int n = mp3_stream_read(&s_stream, s_chunk, CHUNK_FRAMES, &r);
        total += (uint64_t)n;
        if (n < CHUNK_FRAMES || total >= target) {
            break;
        }
        yield_if_busy();
    }
    int64_t elapsed_us = esp_timer_get_time() - start;
    out->decoded_ms = (uint32_t)(total * 1000 / MP3_OUT_RATE);
    out->decode_time_ms = (uint32_t)(elapsed_us / 1000);
    out->frames = s_stream.frames;
    out->complete = r == MP3_END;
    close_track();
    return (r == MP3_OK || r == MP3_END) ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

static void handle_cmd(const cmd_t *cmd)
{
    size_t count = s_track_count;

    switch (cmd->type) {
    case CMD_PLAY:
        if (count == 0) {
            ESP_LOGW(TAG, "Nenhuma música na lista. Coloque arquivos .mp3 no cartão e rode: rescan");
            break;
        }
        if (cmd->index >= 0) {
            // Pelo número da música no cartão: toca em todas as músicas, em ordem.
            lock();
            int pos = set_queue(0, cmd->index, false);
            unlock();
            begin_playback(pos, 0);
        } else if (s_state == PLAYER_PAUSED) {
            resume_playback();
        } else if (s_state == PLAYER_STOPPED) {
            uint32_t offset = s_resume_offset;
            s_resume_offset = 0;
            begin_playback(s_queue_pos >= 0 ? s_queue_pos : 0, offset);
        }
        break;

    case CMD_PLAY_LIST:
        if (cmd->index >= 0 && (size_t)cmd->index < s_playlist_count) {
            lock();
            int pos = set_queue(cmd->index, cmd->pos, cmd->shuffle);
            unlock();
            ESP_LOGI(TAG, "Playlist %s%s.", s_playlists[cmd->index].name, cmd->shuffle ? ", em ordem aleatória" : "");
            begin_playback(pos, 0);
        }
        break;

    case CMD_PAUSE:
        if (s_state == PLAYER_PLAYING) {
            pause_playback();
        }
        break;

    case CMD_SLEEP:
        s_sleep_requested = true;  // a tarefa dorme no laço principal (go_to_sleep)
        break;

    case CMD_TOGGLE:
        if (s_state == PLAYER_PLAYING) {
            pause_playback();
        } else {
            cmd_t play = {.type = CMD_PLAY, .index = -1};
            handle_cmd(&play);
        }
        break;

    case CMD_STOP:
        if (s_state != PLAYER_STOPPED) {
            save_position(0);  // o próximo play começa a música do início
            stop_playback();
            s_resume_offset = 0;
            ESP_LOGI(TAG, "Parado.");
        }
        break;

    case CMD_NEXT:
        if (s_queue_len > 0) {
            begin_playback(s_queue_pos < 0 ? 0 : (s_queue_pos + 1) % (int)s_queue_len, 0);
        }
        break;

    case CMD_PREV:
        if (s_queue_len > 0) {
            int target = s_queue_pos < 0 ? 0 : s_queue_pos;
            if (!(s_open && s_pos_ms > PREV_RESTART_MS)) {
                target = (target - 1 + (int)s_queue_len) % (int)s_queue_len;
            }
            begin_playback(target, 0);
        }
        break;

    case CMD_LOAD:
        s_cmd_result = load_tracks();
        xSemaphoreGive(s_done);
        break;

    case CMD_INFO:
        s_cmd_result = analyze(cmd->index, cmd->decode_ms, cmd->info);
        xSemaphoreGive(s_done);
        break;
    }
}

// Para a música guardando a posição, libera os buffers e apaga a própria tarefa.
// A pilha (24 KB) volta para a memória pela tarefa ociosa logo depois.
static void go_to_sleep(void)
{
    s_sleep_requested = false;
    if (s_state != PLAYER_STOPPED) {
        uint32_t offset = s_open ? s_stream.frame_offset : s_resume_offset;
        save_position(offset);
        stop_playback();
        s_resume_offset = offset;  // o próximo play continua dali
    }
    pcm_ring_reset(&s_ring);       // vazio: quem ler o buffer não toca na memória
    uint8_t *ring = s_ring.buf;
    s_ring.buf = NULL;
    free(ring);
    free(s_in_buf);
    s_in_buf = NULL;
    s_sleeping = true;
    s_task = NULL;
    ESP_LOGI(TAG, "Player dormindo: memória liberada para o modo de download.");
    s_cmd_result = ESP_OK;
    xSemaphoreGive(s_done);
    vTaskDelete(NULL);
}

static void player_task(void *arg)
{
    for (;;) {
        if (s_sleep_requested) {
            go_to_sleep();  // não volta
        }
        cmd_t cmd;
        bool busy = s_state == PLAYER_PLAYING;
        if (xQueueReceive(s_cmds, &cmd, busy ? 0 : portMAX_DELAY) == pdTRUE) {
            handle_cmd(&cmd);
            continue;
        }
        if (busy) {
            play_step();
        } else {
            s_last_yield = xTaskGetTickCount();
        }
    }
}

// ---------------------------------------------------------------------------
// Funções públicas
// ---------------------------------------------------------------------------

esp_err_t player_init(void)
{
    if (s_task != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    mp3_stream_init(&s_stream);
    s_in_buf = malloc(MP3_IN_BUF);  // RAM interna, alinhada e acessível por DMA (sem PSRAM)
    s_queue = malloc(STORAGE_MAX_TRACKS * sizeof(int));
    uint8_t *ring_buf = malloc(RING_SIZE);
    s_cmds = xQueueCreate(QUEUE_LEN, sizeof(cmd_t));
    s_lock = xSemaphoreCreateMutex();
    s_done = xSemaphoreCreateBinary();
    if (s_in_buf == NULL || s_queue == NULL || ring_buf == NULL || s_cmds == NULL || s_lock == NULL || s_done == NULL) {
        ESP_LOGE(TAG, "Sem memória para o player.");
        return ESP_ERR_NO_MEM;
    }
    pcm_ring_init(&s_ring, ring_buf, RING_SIZE);
    s_buffer_min = RING_SIZE;
    load_settings();

    if (xTaskCreatePinnedToCore(player_task, "player", TASK_STACK, NULL, TASK_PRIORITY, &s_task,
                                TASK_CORE) != pdPASS) {
        s_task = NULL;
        ESP_LOGE(TAG, "Sem memória para a tarefa do player.");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

static esp_err_t send_and_wait(const cmd_t *cmd, uint32_t timeout_ms);

esp_err_t player_sleep(void)
{
    if (s_task == NULL) {
        return s_sleeping ? ESP_OK : ESP_ERR_INVALID_STATE;
    }
    cmd_t cmd = {.type = CMD_SLEEP};
    esp_err_t err = send_and_wait(&cmd, 5000);
    if (err == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(50));  // a tarefa ociosa devolve a pilha do player
    }
    return err;
}

esp_err_t player_wake(void)
{
    if (!s_sleeping) {
        return ESP_OK;
    }
    uint8_t *ring_buf = malloc(RING_SIZE);
    s_in_buf = malloc(MP3_IN_BUF);
    if (ring_buf == NULL || s_in_buf == NULL) {
        free(ring_buf);
        free(s_in_buf);
        s_in_buf = NULL;
        ESP_LOGE(TAG, "Sem memória para acordar o player.");
        return ESP_ERR_NO_MEM;
    }
    pcm_ring_init(&s_ring, ring_buf, RING_SIZE);
    s_buffer_min = RING_SIZE;
    xQueueReset(s_cmds);  // comandos de tocar recebidos enquanto dormia não valem
    s_sleeping = false;
    if (xTaskCreatePinnedToCore(player_task, "player", TASK_STACK, NULL, TASK_PRIORITY, &s_task,
                                TASK_CORE) != pdPASS) {
        s_task = NULL;
        s_sleeping = true;
        free(s_in_buf);
        s_in_buf = NULL;
        s_ring.buf = NULL;
        free(ring_buf);
        ESP_LOGE(TAG, "Sem memória para a tarefa do player.");
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Player de volta.");
    return ESP_OK;
}

bool player_is_sleeping(void)
{
    return s_sleeping;
}

static esp_err_t send(cmd_type_t type, int index)
{
    if (s_task == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    cmd_t cmd = {.type = type, .index = index};
    return xQueueSend(s_cmds, &cmd, pdMS_TO_TICKS(1000)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}

static esp_err_t send_and_wait(const cmd_t *cmd, uint32_t timeout_ms)
{
    if (s_task == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_done, 0);
    if (xQueueSend(s_cmds, cmd, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    if (xSemaphoreTake(s_done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    return s_cmd_result;
}

esp_err_t player_load_tracks(void)
{
    cmd_t cmd = {.type = CMD_LOAD};
    return send_and_wait(&cmd, 30000);
}

size_t player_track_count(void)
{
    return s_track_count;
}

bool player_track_name(size_t index, char *out, size_t size)
{
    if (s_lock == NULL) {
        return false;
    }
    lock();
    bool ok = index < s_track_count;
    if (ok) {
        snprintf(out, size, "%s", short_name(s_tracks[index]));
    }
    unlock();
    return ok;
}

size_t player_playlist_count(void)
{
    return s_playlist_count;
}

bool player_playlist_info(size_t pl, char *name, size_t name_size, size_t *count)
{
    if (s_lock == NULL) {
        return false;
    }
    lock();
    bool ok = pl < s_playlist_count;
    if (ok) {
        if (name != NULL) {
            snprintf(name, name_size, "%s", s_playlists[pl].name);
        }
        if (count != NULL) {
            *count = s_playlists[pl].count;
        }
    }
    unlock();
    return ok;
}

bool player_playlist_track(size_t pl, size_t pos, char *out, size_t size)
{
    if (s_lock == NULL) {
        return false;
    }
    lock();
    bool ok = pl < s_playlist_count && pos < s_playlists[pl].count;
    if (ok) {
        snprintf(out, size, "%s", short_name(s_tracks[s_playlists[pl].items[pos]]));
    }
    unlock();
    return ok;
}

esp_err_t player_play_playlist(size_t pl, int pos, bool shuffle)
{
    if (s_task == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (pl >= s_playlist_count) {
        return ESP_ERR_NOT_FOUND;
    }
    cmd_t cmd = {.type = CMD_PLAY_LIST, .index = (int)pl, .pos = pos, .shuffle = shuffle};
    return xQueueSend(s_cmds, &cmd, pdMS_TO_TICKS(1000)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t player_play(int index)
{
    if (index >= 0 && (size_t)index >= s_track_count) {
        return ESP_ERR_NOT_FOUND;
    }
    return send(CMD_PLAY, index);
}

esp_err_t player_pause(void)
{
    return send(CMD_PAUSE, 0);
}

esp_err_t player_toggle(void)
{
    return send(CMD_TOGGLE, 0);
}

esp_err_t player_stop(void)
{
    return send(CMD_STOP, 0);
}

esp_err_t player_next(void)
{
    return send(CMD_NEXT, 0);
}

esp_err_t player_prev(void)
{
    return send(CMD_PREV, 0);
}

esp_err_t player_set_volume(int volume)
{
    if (volume < 0 || volume > 100) {
        return ESP_ERR_INVALID_ARG;
    }
    apply_volume_setting(volume);
    save_volume();
    return ESP_OK;
}

int player_get_volume(void)
{
    return s_volume;
}

void player_set_radio(bool on)
{
    s_radio = on;
}

bool player_get_radio(void)
{
    return s_radio;
}

void player_get_status(player_status_t *st)
{
    memset(st, 0, sizeof(*st));
    st->state = s_state;
    st->volume = s_volume;
    st->underruns = s_underruns;
    st->radio = s_radio;
    st->dropped_ms = (uint32_t)(s_dropped / BYTES_PER_MS);
    st->track = -1;
    st->queue_pos = -1;
    if (s_lock == NULL) {
        return;
    }
    size_t buffered = pcm_ring_used(&s_ring);
    st->buffer_ms = (uint32_t)(buffered / BYTES_PER_MS);
    uint32_t lowest = s_buffer_min;
    s_buffer_min = (uint32_t)buffered;  // recomeça a medir a partir de agora
    st->buffer_min_ms = (lowest < buffered ? lowest : (uint32_t)buffered) / BYTES_PER_MS;
    uint32_t pos = s_pos_ms;
    st->position_ms = pos > st->buffer_ms ? pos - st->buffer_ms : 0;
    st->stack_free = s_task != NULL ? (uint32_t)uxTaskGetStackHighWaterMark(s_task) : 0;

    lock();
    st->track = s_current;
    st->track_count = s_track_count;
    st->playlist = s_playlist;
    if ((size_t)s_playlist < s_playlist_count) {
        snprintf(st->playlist_name, sizeof(st->playlist_name), "%s", s_playlists[s_playlist].name);
    }
    st->queue_pos = s_queue_pos;
    st->queue_len = s_queue_len;
    st->shuffle = s_shuffle;
    if (s_state != PLAYER_STOPPED) {
        snprintf(st->name, sizeof(st->name), "%s", s_name);
        st->duration_ms = s_info.duration_ms;
        st->sample_rate = s_info.sample_rate;
        st->channels = s_info.channels;
        st->bitrate_kbps = s_info.bitrate_kbps;
    } else if (s_current >= 0 && (size_t)s_current < s_track_count) {
        snprintf(st->name, sizeof(st->name), "%s", short_name(s_tracks[s_current]));
    }
    unlock();
}

esp_err_t player_file_info(size_t index, uint32_t decode_ms, player_file_info_t *info)
{
    if (info == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    cmd_t cmd = {.type = CMD_INFO, .index = (int)index, .decode_ms = decode_ms, .info = info};
    return send_and_wait(&cmd, decode_ms == 0 ? 600000 : decode_ms + 30000);
}
