// Interface da pulseira (Partes 3 e 5).
// Documentação oficial: docs/hardware/README.md, Parte 5, "Mapa de controles".
//
// Telas:
// - Playlists (a inicial) e as músicas de uma playlist: girar move a seleção;
//   cima confirma (toque: abre ou toca em ordem; segurar: ordem aleatória);
//   baixo volta.
// - "Tocando": cima = tocar/pausar; baixo = volta à lista da playlist. Abre
//   sozinha quando uma música começa, e as listas voltam para ela depois de
//   10 s sem uso (se houver música tocando ou pausada).
// - Volume (segurar o baixo em qualquer tela): o giro muda de 5 em 5; fecha
//   só com um toque no baixo. Na tela "Tocando", girar muda o volume na hora
//   e a barra fecha sozinha em 2 s, como nos botões laterais de volume.
// - Bluetooth (item "Bluetooth" da lista de playlists, ou segurar o clique do
//   giratório por 5 s): busca os fones; girar
//   passa de um para outro; o clique do giratório (ou o cima) conecta; o
//   baixo volta para a tela de antes.
// - Receber músicas (último item da lista de playlists, depois do Bluetooth): liga o modo de
//   download pelo Wi-Fi e mostra o endereço e o código de pareamento para o
//   app; o baixo encerra e volta. Enquanto ela está aberta, a música fica
//   pausada e as laterais, o volume e o Bluetooth não agem (Parte 4).
// - As laterais são sempre próxima e anterior, em qualquer tela.
//
// A tarefa "ui" espera os eventos dos botões por até 100 ms e, a cada 250 ms,
// confere o estado e redesenha só o que mudou.

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "bt_audio.h"
#include "display.h"
#include "input.h"
#include "player.h"
#include "transfer.h"
#include "ui.h"

static const char *TAG = "ui";

#define TASK_STACK       6144
#define TASK_PRIORITY    3      // abaixo dos botões, do player e do Bluetooth
#define REFRESH_MS       250
#define VOLUME_STEP      5
#define IDLE_RETURN_MS   10000  // listas sem uso voltam para "Tocando"
#define VOLUME_AUTO_MS   2000   // a barra aberta pelos botões laterais fecha sozinha
#define BT_HOLD_MS       5000   // segurar o clique do giratório abre o Bluetooth
#define BT_SCAN_SECONDS  8
#define BT_MAX_FOUND     12
#define BT_CONNECT_MS    25000  // desiste de conectar depois disso
#define BT_DONE_MS       1500   // tempo mostrando "Conectado!" antes de voltar

// Cores.
#define BG      DISPLAY_RGB(10, 14, 28)
#define ACCENT  DISPLAY_RGB(255, 120, 40)
#define TEXT    DISPLAY_WHITE
#define MUTED   DISPLAY_RGB(140, 150, 170)
#define TRACK   DISPLAY_RGB(50, 58, 80)

// Posições da tela "Tocando" (a tela é redonda, de raio 120).
#define CX          120
#define HEADER_Y    34
#define TITLE_Y     70
#define BAR_X0      40
#define BAR_X1      200
#define BAR_Y       124
#define KNOB_R      6
#define TIME_Y      136
#define ICON_Y      186
#define ICON_R      26

// Listas: 5 linhas, a do meio selecionada.
#define ROW_H       34
#define LIST_SIDE   2

typedef enum {
    SCREEN_PLAYLISTS,
    SCREEN_TRACKS,
    SCREEN_PLAYING,
    SCREEN_VOLUME,
    SCREEN_BT,
    SCREEN_TRANSFER,
} screen_t;

#define BT_ITEM       "Bluetooth"        // penúltimo item da lista de playlists
#define TRANSFER_ITEM "Receber músicas"  // último item da lista de playlists

// O que está desenhado na tela "Tocando" e na de volume.
typedef struct {
    bool valid;
    char header[64];
    char title[96];
    char pos[12];
    char dur[12];
    int bar_done;
    int icon;           // 0 = tocar (triângulo), 1 = pausa
    int volume;
} shown_t;

// O que está desenhado numa lista.
typedef struct {
    bool valid;
    screen_t screen;
    int playlist;
    int sel;
    size_t count;
    char title[64];
} list_shown_t;

typedef enum {
    BT_SCANNING,
    BT_LIST,
    BT_CONNECTING,
    BT_DONE,
    BT_FAILED,
} bt_phase_t;

// O que está desenhado na tela do Bluetooth.
typedef struct {
    bool valid;
    char status[48];
    char name[BT_AUDIO_NAME_MAX];
    char detail[64];
    char hint[48];
    bool arrows;
} bt_shown_t;

// O que está desenhado na tela "Receber músicas".
typedef struct {
    bool valid;
    char status[64];
    char code[16];
    char addr[32];
    char progress[96];
} transfer_shown_t;

static volatile bool s_enabled = true;
static screen_t s_screen = SCREEN_PLAYLISTS;
static screen_t s_volume_return = SCREEN_PLAYING;  // para onde o volume volta
static bool s_volume_auto;   // barra aberta pelos botões laterais de volume
static screen_t s_bt_return = SCREEN_PLAYLISTS;    // para onde o Bluetooth volta
static shown_t s_shown;
static list_shown_t s_list_shown;
static bt_shown_t s_bt_shown;
static transfer_shown_t s_tf_shown;
static int s_pl_sel;           // playlist selecionada
static int s_tr_playlist;      // playlist aberta
static int s_tr_sel;           // música selecionada na playlist aberta
static TickType_t s_last_input;

// Bluetooth: a busca roda numa tarefa à parte, porque leva uns 10 s.
static bt_audio_device_t s_bt_found[BT_MAX_FOUND];
static volatile size_t s_bt_found_count;
static volatile bool s_scan_running;
static volatile bool s_scan_done;
static TickType_t s_scan_start;
static bt_audio_device_t s_bt_list[BT_MAX_FOUND + 1];  // o conectado primeiro, depois os achados
static size_t s_bt_count;
static int s_bt_sel;
static bt_phase_t s_bt_phase;
static TickType_t s_bt_phase_since;
static uint8_t s_bt_target[6];

static uint32_t ms_since(TickType_t since)
{
    return (uint32_t)((xTaskGetTickCount() - since) * portTICK_PERIOD_MS);
}

static void format_time(uint32_t ms, char *out, size_t size)
{
    uint32_t s = ms / 1000;
    snprintf(out, size, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

// Nome da música sem as pastas e sem o ".mp3".
static void song_title(const char *name, char *out, size_t size)
{
    const char *base = strrchr(name, '/');
    base = base != NULL ? base + 1 : name;
    snprintf(out, size, "%s", base);
    size_t len = strlen(out);
    if (len > 4 && strcasecmp(out + len - 4, ".mp3") == 0) {
        out[len - 4] = '\0';
    }
}

// Escreve um texto centralizado no lugar de outro: apaga antes o lugar do
// anterior, para não sobrar pedaço dele (só acontece quando o texto muda).
static void text_line(const char *text, const char *old, int y, const display_font_t *font, uint16_t color,
                      int max_width)
{
    int old_w = display_text_width(font, old);
    old_w = old_w < max_width ? old_w : max_width;
    if (old_w > 0) {
        display_fill_rect(CX - old_w / 2 - 3, y, CX + old_w / 2 + 3, y + display_font_height(font), BG);
    }
    display_text(CX, y, text, font, color, BG, DISPLAY_ALIGN_CENTER, max_width);
}

// Redesenha a barra de tempo entre as colunas xa e xb.
static void draw_bar(int xa, int xb, int done)
{
    display_fill_rect(xa, BAR_Y - KNOB_R - 1, xb, BAR_Y + KNOB_R + 2, BG);
    int a0 = xa > BAR_X0 ? xa : BAR_X0;
    int a1 = xb < done ? xb : done;
    if (a0 < a1) {
        display_fill_rect(a0, BAR_Y - 2, a1, BAR_Y + 2, ACCENT);
    }
    int t0 = xa > done ? xa : done;
    int t1 = xb < BAR_X1 ? xb : BAR_X1;
    if (t0 < t1) {
        display_fill_rect(t0, BAR_Y - 2, t1, BAR_Y + 2, TRACK);
    }
    display_fill_circle(done, BAR_Y, KNOB_R, ACCENT);
}

static void draw_icon(int pause)
{
    display_fill_circle(CX, ICON_Y, ICON_R, ACCENT);
    if (pause) {
        display_fill_rect(CX - 9, ICON_Y - 12, CX - 3, ICON_Y + 12, BG);
        display_fill_rect(CX + 3, ICON_Y - 12, CX + 9, ICON_Y + 12, BG);
    } else {
        display_fill_triangle(CX - 7, ICON_Y - 13, CX - 7, ICON_Y + 13, CX + 13, ICON_Y, BG);
    }
}

static void draw_playing(bool full)
{
    player_status_t st;
    player_get_status(&st);
    bt_audio_state_t bt = bt_audio_get_state();
    bool phone_ok = bt == BT_AUDIO_STATE_CONNECTED || bt == BT_AUDIO_STATE_STREAMING;

    shown_t now = {.valid = true, .volume = st.volume};
    if (st.track_count == 0) {
        snprintf(now.header, sizeof(now.header), "Sem músicas");
        snprintf(now.title, sizeof(now.title), "Coloque MP3 no cartão");
    } else {
        const char *what = st.state == PLAYER_PLAYING ? "Tocando" : st.state == PLAYER_PAUSED ? "Pausado" : "Parado";
        if (!phone_ok) {
            snprintf(now.header, sizeof(now.header), "Sem fone · %s", what);
        } else if (st.queue_pos >= 0) {
            snprintf(now.header, sizeof(now.header), "%s · %d de %u", what, st.queue_pos + 1, (unsigned)st.queue_len);
        } else {
            snprintf(now.header, sizeof(now.header), "%s", what);
        }
        song_title(st.name, now.title, sizeof(now.title));
    }
    bool active = st.state != PLAYER_STOPPED;
    format_time(active ? st.position_ms : 0, now.pos, sizeof(now.pos));
    format_time(active ? st.duration_ms : 0, now.dur, sizeof(now.dur));
    uint32_t dur = st.duration_ms > 0 ? st.duration_ms : 1;
    uint32_t pos = active ? (st.position_ms < dur ? st.position_ms : dur) : 0;
    now.bar_done = BAR_X0 + (int)((uint64_t)(BAR_X1 - BAR_X0) * pos / dur);
    now.icon = st.state == PLAYER_PLAYING ? 1 : 0;

    if (full || !s_shown.valid) {
        display_fill(BG);
        memset(&s_shown, 0, sizeof(s_shown));
        draw_bar(BAR_X0 - KNOB_R - 1, BAR_X1 + KNOB_R + 2, now.bar_done);
        draw_icon(now.icon);
        display_draw_ring(CX, CX, 119, 115, TRACK);
    } else {
        if (now.bar_done != s_shown.bar_done) {
            int lo = now.bar_done < s_shown.bar_done ? now.bar_done : s_shown.bar_done;
            int hi = now.bar_done > s_shown.bar_done ? now.bar_done : s_shown.bar_done;
            draw_bar(lo - KNOB_R - 1, hi + KNOB_R + 2, now.bar_done);
        }
        if (now.icon != s_shown.icon) {
            draw_icon(now.icon);
        }
    }
    if (strcmp(now.header, s_shown.header) != 0) {
        text_line(now.header, s_shown.header, HEADER_Y, &display_font_small, MUTED, 180);
    }
    if (strcmp(now.title, s_shown.title) != 0) {
        text_line(now.title, s_shown.title, TITLE_Y, &display_font_medium, TEXT, 206);
    }
    if (strcmp(now.pos, s_shown.pos) != 0) {
        if (strlen(now.pos) != strlen(s_shown.pos)) {
            display_fill_rect(BAR_X0 - 4, TIME_Y, CX - 10, TIME_Y + display_font_height(&display_font_small), BG);
        }
        display_text(BAR_X0, TIME_Y, now.pos, &display_font_small, MUTED, BG, DISPLAY_ALIGN_LEFT, 0);
    }
    if (strcmp(now.dur, s_shown.dur) != 0) {
        if (strlen(now.dur) != strlen(s_shown.dur)) {
            display_fill_rect(CX + 10, TIME_Y, BAR_X1 + 4, TIME_Y + display_font_height(&display_font_small), BG);
        }
        display_text(BAR_X1, TIME_Y, now.dur, &display_font_small, MUTED, BG, DISPLAY_ALIGN_RIGHT, 0);
    }
    s_shown = now;
}

// Tela de volume: anel na borda que enche no sentido horário e o número no meio.
static void draw_volume(bool full)
{
    int volume = player_get_volume();
    char text[12];
    char old[12];
    snprintf(text, sizeof(text), "%d", volume);
    snprintf(old, sizeof(old), "%d", s_shown.volume);
    int sweep_now = volume * 360 / 100;
    int sweep_old = s_shown.volume * 360 / 100;

    if (full || !s_shown.valid) {
        display_fill(BG);
        memset(&s_shown, 0, sizeof(s_shown));
        s_shown.valid = true;
        display_draw_ring(CX, CX, 118, 104, TRACK);
        display_draw_arc(CX, CX, 118, 104, 0, sweep_now, ACCENT);
        display_text(CX, 70, "Volume", &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER, 0);
        old[0] = '\0';
    } else if (sweep_now > sweep_old) {
        display_draw_arc(CX, CX, 118, 104, sweep_old, sweep_now - sweep_old, ACCENT);
    } else if (sweep_now < sweep_old) {
        display_draw_arc(CX, CX, 118, 104, sweep_now, sweep_old - sweep_now, TRACK);
    }
    if (strcmp(text, old) != 0) {
        if (strlen(text) != strlen(old)) {
            display_fill_rect(CX - 50, 98, CX + 50, 98 + display_font_height(&display_font_large), BG);
        }
        display_text(CX, 98, text, &display_font_large, TEXT, BG, DISPLAY_ALIGN_CENTER, 0);
    }
    s_shown.volume = volume;
}

// Fonte grande se o texto couber na largura; senão, a pequena.
static const display_font_t *fit_font(const char *text, int width)
{
    return display_text_width(&display_font_medium, text) <= width - 12 ? &display_font_medium : &display_font_small;
}

// ---------------------------------------------------------------------------
// Listas: playlists e músicas de uma playlist
// ---------------------------------------------------------------------------

// Largura da linha k da lista (k = 0 no meio), para caber na tela redonda.
static int row_margin(int k)
{
    k = k < 0 ? -k : k;
    return k == 0 ? 18 : (k == 1 ? 26 : 44);
}

static size_t list_count(screen_t screen)
{
    if (screen == SCREEN_PLAYLISTS) {
        return player_playlist_count() + 2;  // + "Bluetooth" e "Receber músicas"
    }
    size_t count = 0;
    player_playlist_info((size_t)s_tr_playlist, NULL, 0, &count);
    return count;
}

static void list_item(screen_t screen, int index, char *out, size_t size)
{
    out[0] = '\0';
    if (screen == SCREEN_PLAYLISTS) {
        if ((size_t)index == player_playlist_count()) {
            snprintf(out, size, "%s", BT_ITEM);
        } else if ((size_t)index == player_playlist_count() + 1) {
            snprintf(out, size, "%s", TRANSFER_ITEM);
        } else {
            player_playlist_info((size_t)index, out, size, NULL);
        }
    } else {
        char name[96];
        if (player_playlist_track((size_t)s_tr_playlist, (size_t)index, name, sizeof(name))) {
            song_title(name, out, size);
        }
    }
}

static void draw_list(bool full)
{
    screen_t screen = s_screen;
    size_t count = list_count(screen);
    int sel = screen == SCREEN_PLAYLISTS ? s_pl_sel : s_tr_sel;
    if (count > 0 && sel >= (int)count) {
        sel = (int)count - 1;
    }
    char title[64];
    if (screen == SCREEN_PLAYLISTS) {
        snprintf(title, sizeof(title), "Playlists");
    } else if (!player_playlist_info((size_t)s_tr_playlist, title, sizeof(title), NULL)) {
        title[0] = '\0';
    }
    bool same_list = s_list_shown.valid && s_list_shown.screen == screen &&
                     (screen == SCREEN_PLAYLISTS || s_list_shown.playlist == s_tr_playlist);
    if (full || !same_list) {
        display_fill(BG);
        display_draw_ring(CX, CX, 119, 115, TRACK);
        memset(&s_list_shown, 0, sizeof(s_list_shown));
        s_list_shown.sel = -1;
    }
    if (strcmp(title, s_list_shown.title) != 0) {
        display_text_box(66, 12, 174, 34, title, &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER);
    }
    if (sel != s_list_shown.sel || count != s_list_shown.count) {
        for (int k = -LIST_SIDE; k <= LIST_SIDE; k++) {
            int index = sel + k;
            int yc = CX + k * ROW_H;
            int m = row_margin(k);
            char text[96] = "";
            if (count == 0 && k == 0) {
                snprintf(text, sizeof(text), screen == SCREEN_PLAYLISTS ? "Nenhuma música" : "Playlist vazia");
            } else if (index >= 0 && index < (int)count) {
                list_item(screen, index, text, sizeof(text));
            }
            bool selected = k == 0 && count > 0;
            display_text_box(m, yc - ROW_H / 2 + 1, 240 - m, yc + ROW_H / 2 - 1, text,
                             k == 0 ? fit_font(text, 240 - 2 * m) : &display_font_small,
                             selected ? TEXT : (k == 0 || k == 1 || k == -1 ? TEXT : MUTED),
                             selected ? ACCENT : BG, DISPLAY_ALIGN_CENTER);
        }
        char footer[32] = "";
        if (count > 0) {
            snprintf(footer, sizeof(footer), "%d de %u", sel + 1, (unsigned)count);
        }
        display_text_box(66, 208, 174, 228, footer, &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER);
    }
    s_list_shown.valid = true;
    s_list_shown.screen = screen;
    s_list_shown.playlist = s_tr_playlist;
    s_list_shown.sel = sel;
    s_list_shown.count = count;
    snprintf(s_list_shown.title, sizeof(s_list_shown.title), "%s", title);
}

// Posição da música atual na playlist (para a lista abrir nela).
static int current_in_playlist(const player_status_t *st)
{
    size_t count = 0;
    if (!player_playlist_info((size_t)st->playlist, NULL, 0, &count)) {
        return 0;
    }
    if (!st->shuffle && st->queue_pos >= 0 && (size_t)st->queue_pos < count) {
        return st->queue_pos;
    }
    char name[96];
    for (size_t i = 0; i < count; i++) {
        if (player_playlist_track((size_t)st->playlist, i, name, sizeof(name)) && strcmp(name, st->name) == 0) {
            return (int)i;
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Bluetooth: busca e escolha do fone
// ---------------------------------------------------------------------------

static void scan_task(void *arg)
{
    size_t n = 0;
    bt_audio_scan(BT_SCAN_SECONDS, true, s_bt_found, BT_MAX_FOUND, &n);
    s_bt_found_count = n;
    s_scan_done = true;
    s_scan_running = false;
    vTaskDelete(NULL);
}

static void start_scan(void)
{
    s_bt_phase = BT_SCANNING;
    s_bt_phase_since = xTaskGetTickCount();
    if (s_scan_running) {
        return;  // uma busca já está em andamento: espera ela
    }
    s_scan_done = false;
    s_scan_running = true;
    s_scan_start = xTaskGetTickCount();
    if (xTaskCreate(scan_task, "bt_scan", 4096, NULL, 2, NULL) != pdPASS) {
        s_scan_running = false;
        s_scan_done = true;
        s_bt_found_count = 0;
    }
}

// Lista do Bluetooth: o fone conectado primeiro (ele não aparece na busca),
// depois os achados.
static void build_bt_list(void)
{
    s_bt_count = 0;
    bt_audio_device_t connected;
    bool has_connected = bt_audio_get_connected(&connected);
    if (has_connected) {
        s_bt_list[s_bt_count++] = connected;
    }
    for (size_t i = 0; i < s_bt_found_count && s_bt_count < BT_MAX_FOUND + 1; i++) {
        if (has_connected && memcmp(s_bt_found[i].addr, connected.addr, 6) == 0) {
            continue;
        }
        s_bt_list[s_bt_count++] = s_bt_found[i];
    }
    s_bt_sel = 0;
}

static bool is_connected_to(const uint8_t addr[6])
{
    bt_audio_device_t dev;
    return bt_audio_get_connected(&dev) && memcmp(dev.addr, addr, 6) == 0;
}

static void bt_choose(void)
{
    if (s_bt_phase == BT_SCANNING || s_bt_phase == BT_CONNECTING || s_bt_phase == BT_DONE) {
        return;
    }
    if (s_bt_count == 0) {
        start_scan();  // nada encontrado: busca de novo
        return;
    }
    const bt_audio_device_t *dev = &s_bt_list[s_bt_sel];
    memcpy(s_bt_target, dev->addr, 6);
    s_bt_phase_since = xTaskGetTickCount();
    if (is_connected_to(dev->addr)) {
        s_bt_phase = BT_DONE;
        return;
    }
    if (bt_audio_connect(dev->addr, dev->name, 0) == ESP_OK) {
        s_bt_phase = BT_CONNECTING;
    } else {
        s_bt_phase = BT_FAILED;
    }
}

static void bt_update(void)
{
    if (s_bt_phase == BT_SCANNING && s_scan_done) {
        build_bt_list();
        s_bt_phase = BT_LIST;
    } else if (s_bt_phase == BT_CONNECTING) {
        if (is_connected_to(s_bt_target)) {
            s_bt_phase = BT_DONE;
            s_bt_phase_since = xTaskGetTickCount();
        } else if (ms_since(s_bt_phase_since) > BT_CONNECT_MS ||
                   (ms_since(s_bt_phase_since) > 2000 && bt_audio_get_state() == BT_AUDIO_STATE_DISCONNECTED)) {
            s_bt_phase = BT_FAILED;
        }
    }
}

static const char *signal_text(int8_t rssi)
{
    if (rssi == BT_AUDIO_RSSI_UNKNOWN) {
        return "";
    }
    return rssi >= -60 ? "sinal forte" : (rssi >= -75 ? "sinal médio" : "sinal fraco");
}

static void draw_bt(bool full)
{
    bt_shown_t now = {.valid = true};
    snprintf(now.hint, sizeof(now.hint), "Baixo: voltar");
    switch (s_bt_phase) {
    case BT_SCANNING:
        snprintf(now.status, sizeof(now.status), "Buscando fones... %lu s",
                 (unsigned long)(ms_since(s_scan_start) / 1000));
        snprintf(now.name, sizeof(now.name), "Aguarde");
        break;
    default:
        if (s_bt_count == 0) {
            snprintf(now.status, sizeof(now.status), "Nenhum fone encontrado");
            snprintf(now.name, sizeof(now.name), "Buscar de novo");
            snprintf(now.hint, sizeof(now.hint), "Clique para buscar");
        } else {
            const bt_audio_device_t *dev = &s_bt_list[s_bt_sel];
            snprintf(now.status, sizeof(now.status), "%u %s", (unsigned)s_bt_count,
                     s_bt_count == 1 ? "fone disponível" : "fones disponíveis");
            if (dev->name[0] != '\0') {
                snprintf(now.name, sizeof(now.name), "%s", dev->name);
            } else {
                bt_audio_addr_to_str(dev->addr, now.name, sizeof(now.name));
            }
            bool connected = is_connected_to(dev->addr);
            snprintf(now.detail, sizeof(now.detail), "%d de %u%s%s", s_bt_sel + 1, (unsigned)s_bt_count,
                     connected ? " · conectado" : (signal_text(dev->rssi)[0] ? " · " : ""),
                     connected ? "" : signal_text(dev->rssi));
            now.arrows = s_bt_count > 1;
            if (s_bt_phase == BT_CONNECTING) {
                snprintf(now.hint, sizeof(now.hint), "Conectando...");
            } else if (s_bt_phase == BT_DONE) {
                snprintf(now.hint, sizeof(now.hint), "Conectado!");
            } else if (s_bt_phase == BT_FAILED) {
                snprintf(now.hint, sizeof(now.hint), "Não conectou");
            } else {
                snprintf(now.hint, sizeof(now.hint), connected ? "Já conectado" : "Clique para conectar");
            }
        }
        break;
    }

    if (full || !s_bt_shown.valid) {
        display_fill(BG);
        display_draw_ring(CX, CX, 119, 115, TRACK);
        display_text_box(40, 20, 200, 46, "Bluetooth", &display_font_medium, TEXT, BG, DISPLAY_ALIGN_CENTER);
        memset(&s_bt_shown, 0, sizeof(s_bt_shown));
    }
    if (strcmp(now.status, s_bt_shown.status) != 0) {
        display_text_box(30, 52, 210, 74, now.status, &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER);
    }
    if (strcmp(now.name, s_bt_shown.name) != 0) {
        bool device = s_bt_phase != BT_SCANNING && s_bt_count > 0;
        display_text_box(24, 98, 216, 134, now.name, fit_font(now.name, 192), TEXT, device ? ACCENT : BG,
                         DISPLAY_ALIGN_CENTER);
    }
    if (now.arrows != s_bt_shown.arrows || !s_bt_shown.valid) {
        // Setas dos lados: girar mostra o próximo fone.
        uint16_t c = now.arrows ? MUTED : BG;
        display_fill_triangle(18, 108, 18, 124, 9, 116, c);
        display_fill_triangle(222, 108, 222, 124, 231, 116, c);
    }
    if (strcmp(now.detail, s_bt_shown.detail) != 0) {
        display_text_box(30, 140, 210, 162, now.detail, &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER);
    }
    if (strcmp(now.hint, s_bt_shown.hint) != 0) {
        display_text_box(26, 176, 214, 198, now.hint, &display_font_small, TEXT, BG, DISPLAY_ALIGN_CENTER);
    }
    s_bt_shown = now;
}

// ---------------------------------------------------------------------------
// Receber músicas (modo de download pelo Wi-Fi, Parte 4)
// ---------------------------------------------------------------------------

static void draw_transfer(bool full)
{
    transfer_status_t st;
    transfer_get_status(&st);
    transfer_shown_t now = {.valid = true};
    switch (st.state) {
    case TRANSFER_CONNECTING:
        snprintf(now.status, sizeof(now.status), "Conectando ao Wi-Fi...");
        snprintf(now.code, sizeof(now.code), "...");
        break;
    case TRANSFER_WAITING:
    case TRANSFER_SESSION:
        snprintf(now.status, sizeof(now.status), "%s",
                 st.state == TRANSFER_SESSION ? "App conectado" : "Código para o app:");
        snprintf(now.code, sizeof(now.code), "%s", st.code);
        snprintf(now.addr, sizeof(now.addr), "%s:%u", st.ip, st.port);
        if (st.current[0] != '\0') {
            snprintf(now.progress, sizeof(now.progress), "%u%% %s", st.percent, st.current);
        } else if (st.received > 0) {
            snprintf(now.progress, sizeof(now.progress), "%lu %s", (unsigned long)st.received,
                     st.received == 1 ? "música recebida" : "músicas recebidas");
        }
        break;
    case TRANSFER_ERROR:
        snprintf(now.status, sizeof(now.status), "Não deu para receber");
        snprintf(now.progress, sizeof(now.progress), "%s", st.message);
        break;
    default:
        snprintf(now.status, sizeof(now.status), "Encerrando...");
        break;
    }

    if (full || !s_tf_shown.valid) {
        display_fill(BG);
        display_draw_ring(CX, CX, 119, 115, TRACK);
        display_text_box(30, 20, 210, 46, TRANSFER_ITEM, &display_font_medium, TEXT, BG, DISPLAY_ALIGN_CENTER);
        display_text_box(40, 196, 200, 218, "Baixo: sair", &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER);
        memset(&s_tf_shown, 0, sizeof(s_tf_shown));
    }
    if (strcmp(now.status, s_tf_shown.status) != 0) {
        display_text_box(24, 54, 216, 76, now.status, &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER);
    }
    if (strcmp(now.code, s_tf_shown.code) != 0) {
        display_text_box(24, 82, 216, 126, now.code, &display_font_large, ACCENT, BG, DISPLAY_ALIGN_CENTER);
    }
    if (strcmp(now.addr, s_tf_shown.addr) != 0) {
        display_text_box(20, 132, 220, 154, now.addr, &display_font_small, TEXT, BG, DISPLAY_ALIGN_CENTER);
    }
    if (strcmp(now.progress, s_tf_shown.progress) != 0) {
        display_text_box(26, 162, 214, 186, now.progress, &display_font_small, TEXT, BG, DISPLAY_ALIGN_CENTER);
    }
    s_tf_shown = now;
}

// ---------------------------------------------------------------------------
// Troca de tela e botões
// ---------------------------------------------------------------------------

static void show(screen_t screen)
{
    if (screen != SCREEN_VOLUME) {
        s_volume_auto = false;
    }
    s_screen = screen;
    s_shown.valid = false;  // a próxima atualização desenha a tela inteira
    s_list_shown.valid = false;
    s_bt_shown.valid = false;
    s_tf_shown.valid = false;
}

static void open_bt(void)
{
    s_bt_return = s_screen == SCREEN_VOLUME ? s_volume_return : s_screen;
    start_scan();
    show(SCREEN_BT);
}

static void move_list(int turn)
{
    size_t count = list_count(s_screen);
    int *sel = s_screen == SCREEN_PLAYLISTS ? &s_pl_sel : &s_tr_sel;
    int v = *sel + turn;
    v = v < 0 ? 0 : (count > 0 && v >= (int)count ? (int)count - 1 : v);
    *sel = count > 0 ? v : 0;
}

static void play_from_list(bool shuffle)
{
    if (s_screen == SCREEN_PLAYLISTS) {
        if (player_play_playlist((size_t)s_pl_sel, -1, shuffle) == ESP_OK) {
            show(SCREEN_PLAYING);
        }
    } else if (player_play_playlist((size_t)s_tr_playlist, s_tr_sel, shuffle) == ESP_OK) {
        show(SCREEN_PLAYING);
    }
}

// Muda o volume. Com show_bar, abre a barra de volume, que fecha sozinha em 2 s.
static void change_volume(int delta, bool show_bar)
{
    int volume = player_get_volume() + delta;
    volume = volume < 0 ? 0 : (volume > 100 ? 100 : volume);
    player_set_volume(volume);
    if (show_bar && s_screen != SCREEN_VOLUME) {
        s_volume_return = s_screen;
        show(SCREEN_VOLUME);
        s_volume_auto = true;
    }
}

static void handle_event(const input_event_t *evt)
{
    s_last_input = xTaskGetTickCount();

    // Recebendo músicas: só o voltar vale (a música fica pausada).
    if (s_screen == SCREEN_TRANSFER) {
        if (evt->type == INPUT_EVT_CLICK && evt->button == INPUT_BTN_DOWN) {
            transfer_stop();
            show(SCREEN_PLAYLISTS);
        }
        return;
    }

    // Botões laterais de volume (RH-24): mudam o volume em qualquer tela e
    // mostram a barra, que fecha sozinha depois de 2 s.
    if ((evt->type == INPUT_EVT_CLICK || evt->type == INPUT_EVT_LONG_PRESS) &&
        (evt->button == INPUT_BTN_VOL_UP || evt->button == INPUT_BTN_VOL_DOWN)) {
        change_volume(evt->button == INPUT_BTN_VOL_UP ? VOLUME_STEP : -VOLUME_STEP, s_screen != SCREEN_BT);
        return;
    }

    // Valem em qualquer tela: laterais, volume e Bluetooth.
    if (evt->type == INPUT_EVT_CLICK && evt->button == INPUT_BTN_RIGHT) {
        player_next();
        return;
    }
    if (evt->type == INPUT_EVT_CLICK && evt->button == INPUT_BTN_LEFT) {
        player_prev();
        return;
    }
    if (evt->type == INPUT_EVT_LONG_PRESS && evt->button == INPUT_BTN_CLICK && s_screen != SCREEN_BT) {
        open_bt();
        return;
    }
    if (evt->type == INPUT_EVT_LONG_PRESS && evt->button == INPUT_BTN_DOWN && s_screen != SCREEN_VOLUME &&
        s_screen != SCREEN_BT) {
        s_volume_return = s_screen;
        show(SCREEN_VOLUME);
        return;
    }

    bool turn = evt->type == INPUT_EVT_TURN;
    bool up = evt->button == INPUT_BTN_UP && !turn;
    bool down = evt->button == INPUT_BTN_DOWN && !turn;
    bool knob = evt->button == INPUT_BTN_CLICK && !turn;
    bool click = evt->type == INPUT_EVT_CLICK;
    bool hold = evt->type == INPUT_EVT_LONG_PRESS;
    player_status_t st;

    switch (s_screen) {
    case SCREEN_PLAYLISTS:
        if (turn) {
            move_list(evt->turn);
        } else if (up && click && (size_t)s_pl_sel == player_playlist_count()) {
            open_bt();
        } else if (up && click && (size_t)s_pl_sel == player_playlist_count() + 1) {
            transfer_start();
            show(SCREEN_TRANSFER);
        } else if (up && click) {
            s_tr_playlist = s_pl_sel;
            s_tr_sel = 0;
            show(SCREEN_TRACKS);
        } else if (up && hold && (size_t)s_pl_sel < player_playlist_count()) {
            play_from_list(true);
        } else if (down && click) {
            player_get_status(&st);
            if (st.queue_len > 0) {
                show(SCREEN_PLAYING);
            }
        }
        break;

    case SCREEN_TRACKS:
        if (turn) {
            move_list(evt->turn);
        } else if (up && click) {
            play_from_list(false);
        } else if (up && hold) {
            play_from_list(true);
        } else if (down && click) {
            s_pl_sel = s_tr_playlist;
            show(SCREEN_PLAYLISTS);
        }
        break;

    case SCREEN_PLAYING:
        if (turn) {
            // Girar na tela "Tocando" muda o volume (pedido da equipe, 14/12/2026).
            change_volume(evt->turn * VOLUME_STEP, true);
        } else if (up && click) {
            player_toggle();
        } else if (down && click) {
            player_get_status(&st);
            s_tr_playlist = st.playlist;
            s_tr_sel = current_in_playlist(&st);
            show(SCREEN_TRACKS);
        }
        break;

    case SCREEN_VOLUME:
        if (turn) {
            change_volume(evt->turn * VOLUME_STEP, false);
        } else if (up && click) {
            player_toggle();
        } else if (down && click) {
            show(s_volume_return);
        }
        break;

    case SCREEN_TRANSFER:
        break;  // tratado no começo

    case SCREEN_BT:
        if (turn && s_bt_count > 0 && (s_bt_phase == BT_LIST || s_bt_phase == BT_FAILED)) {
            int n = (int)s_bt_count;
            s_bt_sel = ((s_bt_sel + evt->turn) % n + n) % n;
            s_bt_phase = BT_LIST;
        } else if ((knob || up) && click) {
            bt_choose();
        } else if (down && click) {
            show(s_bt_return);
        }
        break;
    }
}

static void redraw(bool full)
{
    switch (s_screen) {
    case SCREEN_PLAYLISTS:
    case SCREEN_TRACKS:
        draw_list(full);
        break;
    case SCREEN_PLAYING:
        draw_playing(full);
        break;
    case SCREEN_VOLUME:
        draw_volume(full);
        break;
    case SCREEN_BT:
        draw_bt(full);
        break;
    case SCREEN_TRANSFER:
        draw_transfer(full);
        break;
    }
}

// Mudanças que não vêm dos botões: uma música começou, as listas ficaram sem
// uso, o Bluetooth terminou a busca ou a conexão.
static void check_automatic(void)
{
    if (s_screen == SCREEN_TRANSFER) {
        if (!transfer_active()) {
            show(SCREEN_PLAYLISTS);  // o app encerrou ou passaram 10 min sem uso
        }
        return;
    }
    if (s_screen == SCREEN_BT) {
        bt_update();
        if (s_bt_phase == BT_DONE && ms_since(s_bt_phase_since) >= BT_DONE_MS) {
            show(s_bt_return);
        }
        return;
    }
    if (s_screen == SCREEN_VOLUME && s_volume_auto && ms_since(s_last_input) >= VOLUME_AUTO_MS) {
        show(s_volume_return);
        return;
    }
    if ((s_screen == SCREEN_PLAYLISTS || s_screen == SCREEN_TRACKS) && ms_since(s_last_input) >= IDLE_RETURN_MS) {
        player_status_t st;
        player_get_status(&st);
        if (st.state != PLAYER_STOPPED) {
            show(SCREEN_PLAYING);
        }
    }
}

static void ui_task(void *arg)
{
    TickType_t last_refresh = 0;
    bool force = true;
    s_last_input = xTaskGetTickCount();
    for (;;) {
        if (!s_enabled || input_test_running()) {
            vTaskDelay(pdMS_TO_TICKS(100));
            force = true;
            continue;
        }
        input_event_t evt;
        if (input_get_event(&evt, 100)) {
            if (display_test_screen()) {
                display_clear_test_screen();  // um botão devolve a tela para a interface
                force = true;
            }
            handle_event(&evt);
        }
        if (display_test_screen()) {
            continue;  // um comando de teste está usando a tela
        }
        check_automatic();
        if (force || ms_since(last_refresh) >= REFRESH_MS || !s_shown.valid) {
            redraw(force);
            last_refresh = xTaskGetTickCount();
            force = false;
        }
    }
}

esp_err_t ui_init(void)
{
    esp_err_t err = display_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "A tela não iniciou: %s", esp_err_to_name(err));
        return err;
    }
    input_set_long_press_ms(INPUT_BTN_CLICK, BT_HOLD_MS);
    // A lista começa na playlist que estava tocando.
    player_status_t st;
    player_get_status(&st);
    s_pl_sel = st.queue_len > 0 ? st.playlist : 0;
    if (xTaskCreate(ui_task, "ui", TASK_STACK, NULL, TASK_PRIORITY, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Interface pronta.");
    return ESP_OK;
}

void ui_set_enabled(bool enabled)
{
    s_enabled = enabled;
    if (enabled) {
        display_clear_test_screen();
        s_shown.valid = false;
        s_list_shown.valid = false;
        s_bt_shown.valid = false;
        s_tf_shown.valid = false;
    }
}

bool ui_is_enabled(void)
{
    return s_enabled;
}
