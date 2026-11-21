// Interface da pulseira (Partes 3 e 5).
// Documentação oficial: docs/hardware/README.md, Parte 5, "Mapa de controles".
//
// Como funciona:
// - A tarefa "ui" espera os eventos dos botões (input) por até 100 ms e, a
//   cada 250 ms, confere o estado do player e redesenha só o que mudou.
// - Tela "Tocando": laterais = próxima e anterior; cima = tocar/pausar;
//   segurar baixo = abre o volume.
// - Volume: o giro muda o volume de 5 em 5; fecha 2 s depois do último giro
//   ou com um toque no baixo. As laterais e o cima continuam valendo.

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
#include "ui.h"

static const char *TAG = "ui";

#define TASK_STACK       5120
#define TASK_PRIORITY    3      // abaixo dos botões, do player e do Bluetooth
#define REFRESH_MS       250
#define VOLUME_CLOSE_MS  2000
#define VOLUME_STEP      5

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

typedef enum {
    SCREEN_PLAYING,
    SCREEN_VOLUME,
} screen_t;

// O que está desenhado agora, para redesenhar só o que mudar.
typedef struct {
    bool valid;
    char header[48];
    char title[96];
    char pos[12];
    char dur[12];
    int bar_done;
    int icon;           // 0 = tocar (triângulo), 1 = pausa
    int volume;
} shown_t;

static volatile bool s_enabled = true;
static screen_t s_screen = SCREEN_PLAYING;
static shown_t s_shown;
static TickType_t s_volume_since;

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
        } else if (st.track >= 0) {
            snprintf(now.header, sizeof(now.header), "%s · %d de %u", what, st.track + 1, (unsigned)st.track_count);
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
    char text[8];
    char old[8];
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

static void show(screen_t screen)
{
    s_screen = screen;
    s_shown.valid = false;  // a próxima atualização desenha a tela inteira
}

static void handle_event(const input_event_t *evt)
{
    if (evt->type == INPUT_EVT_TURN) {
        if (s_screen == SCREEN_VOLUME) {
            int volume = player_get_volume() + evt->turn * VOLUME_STEP;
            volume = volume < 0 ? 0 : (volume > 100 ? 100 : volume);
            player_set_volume(volume);
            s_volume_since = xTaskGetTickCount();
        }
        return;  // na tela "Tocando", o giro não faz nada (RH-18)
    }
    switch (evt->button) {
    case INPUT_BTN_RIGHT:
        if (evt->type == INPUT_EVT_CLICK) {
            player_next();
        }
        break;
    case INPUT_BTN_LEFT:
        if (evt->type == INPUT_EVT_CLICK) {
            player_prev();
        }
        break;
    case INPUT_BTN_UP:
        if (evt->type == INPUT_EVT_CLICK) {
            player_toggle();
        }
        break;
    case INPUT_BTN_DOWN:
        if (evt->type == INPUT_EVT_LONG_PRESS) {
            s_volume_since = xTaskGetTickCount();
            show(SCREEN_VOLUME);
        } else if (evt->type == INPUT_EVT_CLICK && s_screen == SCREEN_VOLUME) {
            show(SCREEN_PLAYING);
        }
        // O toque no baixo fora do volume volta para as listas (Parte 5).
        break;
    default:
        break;  // o clique do giratório não entra no mapa de controles
    }
}

static void ui_task(void *arg)
{
    TickType_t last_refresh = 0;
    bool force = true;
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
            force = force || !s_shown.valid;
        }
        if (display_test_screen()) {
            continue;  // um comando de teste está usando a tela
        }
        if (s_screen == SCREEN_VOLUME && ms_since(s_volume_since) >= VOLUME_CLOSE_MS) {
            show(SCREEN_PLAYING);
        }
        if (force || !s_shown.valid || ms_since(last_refresh) >= REFRESH_MS) {
            bool full = force || !s_shown.valid;
            if (s_screen == SCREEN_VOLUME) {
                draw_volume(full);
            } else {
                draw_playing(full);
            }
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
    }
}

bool ui_is_enabled(void)
{
    return s_enabled;
}
