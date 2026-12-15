// Tela redonda GC9A01 (Parte 3).
// Documentação oficial: docs/hardware/README.md, Parte 3 e tabela de pinos.
//
// A tela só recebe dados (não tem pino de leitura): o ESP32 manda comandos e
// cores pelo SPI. O pino DC diz se o byte é comando (0) ou dado (1).

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "nvs.h"

#include "display.h"
#include "display_priv.h"

static const char *TAG = "display";

// Pinos da tabela de docs/hardware/README.md (HSPI).
#define PIN_SCL   14
#define PIN_SDA   13
#define PIN_CS    15
#define PIN_DC    27
#define PIN_RST   26

#define SPI_HOST_ID   SPI2_HOST          // HSPI; o cartão fica no VSPI
#define SPI_CLOCK_HZ  (20 * 1000 * 1000) // 20 MHz: folga para os fios da protoboard
#define BAND_ROWS     20                 // linhas enviadas de cada vez
#define BAND_BYTES    (DISPLAY_WIDTH * BAND_ROWS * 2)

// Comandos do controlador.
#define CMD_SLPOUT  0x11
#define CMD_INVON   0x21
#define CMD_DISPON  0x29
#define CMD_CASET   0x2A
#define CMD_RASET   0x2B
#define CMD_RAMWR   0x2C
#define CMD_MADCTL  0x36
#define CMD_COLMOD  0x3A

#define MADCTL_BGR  0x08  // a tela guarda as cores na ordem azul, verde, vermelho
#define MADCTL_MX   0x40  // espelha na horizontal
#define MADCTL_MY   0x80  // espelha na vertical

// Este painel desenha espelhado na horizontal. Com MX, a imagem fica certa
// com os pinos da tela para baixo; com MY, com os pinos para cima (MX e MY
// juntos giram 180°). Medido na placa em 21/11/2026.
#define ORIENT_PINS_DOWN  (MADCTL_BGR | MADCTL_MX)
#define ORIENT_PINS_UP    (MADCTL_BGR | MADCTL_MY)

#define NVS_NAMESPACE "display"
#define NVS_KEY_FLIP  "pins_down"
#define COLMOD_16   0x55  // 16 bits por pixel (RGB565)

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t data[12];
} init_cmd_t;

// Sequência de registros do fabricante, copiada do driver esp_lcd_gc9a01 da
// Espressif (esp-bsp, versão 2.0.4, licença Apache 2.0). Sem ela, a tela fica
// escura ou com as cores erradas.
static const init_cmd_t s_init_cmds[] = {
    {0xFE, 0, {0}},
    {0xEF, 0, {0}},
    {0xEB, 1, {0x14}},
    {0x84, 1, {0x60}},
    {0x85, 1, {0xFF}},
    {0x86, 1, {0xFF}},
    {0x87, 1, {0xFF}},
    {0x8E, 1, {0xFF}},
    {0x8F, 1, {0xFF}},
    {0x88, 1, {0x0A}},
    {0x89, 1, {0x23}},
    {0x8A, 1, {0x00}},
    {0x8B, 1, {0x80}},
    {0x8C, 1, {0x01}},
    {0x8D, 1, {0x03}},
    {0x90, 4, {0x08, 0x08, 0x08, 0x08}},
    {0xFF, 3, {0x60, 0x01, 0x04}},
    {0xC3, 1, {0x13}},
    {0xC4, 1, {0x13}},
    {0xC9, 1, {0x30}},
    {0xBE, 1, {0x11}},
    {0xE1, 2, {0x10, 0x0E}},
    {0xDF, 3, {0x21, 0x0C, 0x02}},
    {0xF0, 6, {0x45, 0x09, 0x08, 0x08, 0x26, 0x2A}},
    {0xF1, 6, {0x43, 0x70, 0x72, 0x36, 0x37, 0x6F}},
    {0xF2, 6, {0x45, 0x09, 0x08, 0x08, 0x26, 0x2A}},
    {0xF3, 6, {0x43, 0x70, 0x72, 0x36, 0x37, 0x6F}},
    {0xED, 2, {0x1B, 0x0B}},
    {0xAE, 1, {0x77}},
    {0xCD, 1, {0x63}},
    {0x70, 9, {0x07, 0x07, 0x04, 0x0E, 0x0F, 0x09, 0x07, 0x08, 0x03}},
    {0xE8, 1, {0x34}},
    {0x60, 8, {0x38, 0x0B, 0x6D, 0x6D, 0x39, 0xF0, 0x6D, 0x6D}},
    {0x61, 8, {0x38, 0xF4, 0x6D, 0x6D, 0x38, 0xF7, 0x6D, 0x6D}},
    {0x62, 12, {0x38, 0x0D, 0x71, 0xED, 0x70, 0x70, 0x38, 0x0F, 0x71, 0xEF, 0x70, 0x70}},
    {0x63, 12, {0x38, 0x11, 0x71, 0xF1, 0x70, 0x70, 0x38, 0x13, 0x71, 0xF3, 0x70, 0x70}},
    {0x64, 7, {0x28, 0x29, 0xF1, 0x01, 0xF1, 0x00, 0x07}},
    {0x66, 10, {0x3C, 0x00, 0xCD, 0x67, 0x45, 0x45, 0x10, 0x00, 0x00, 0x00}},
    {0x67, 10, {0x00, 0x3C, 0x00, 0x00, 0x00, 0x01, 0x54, 0x10, 0x32, 0x98}},
    {0x74, 7, {0x10, 0x45, 0x80, 0x00, 0x00, 0x4E, 0x00}},
    {0x98, 2, {0x3E, 0x07}},
    {0x99, 2, {0x3E, 0x07}},
};

static esp_lcd_panel_io_handle_t s_io;
static bool s_ready;
static uint32_t s_clock_hz;
static bool s_pins_down;     // tela com os pinos para baixo (girada 180°)
static bool s_orient_loaded;
static bool s_bus_ready;

#define CHECK(call)                                                      \
    do {                                                                 \
        esp_err_t err_ = (call);                                         \
        if (err_ != ESP_OK) {                                            \
            ESP_LOGE(TAG, "%s: %s", #call, esp_err_to_name(err_));       \
            return err_;                                                 \
        }                                                                \
    } while (0)

static esp_err_t send(uint8_t cmd, const uint8_t *data, size_t len)
{
    return esp_lcd_panel_io_tx_param(s_io, cmd, len > 0 ? data : NULL, len);
}

static void hardware_reset(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_RST,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&cfg);
    gpio_set_level(PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PIN_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(120));
}

esp_err_t display_init(void)
{
    return s_ready ? ESP_OK : display_init_clock(SPI_CLOCK_HZ);
}

esp_err_t display_init_clock(uint32_t clock_hz)
{
    if (s_io != NULL && clock_hz != s_clock_hz) {
        // Outra velocidade: refaz a ligação da tela com o SPI.
        esp_lcd_panel_io_del(s_io);
        s_io = NULL;
        s_ready = false;
    }
    if (s_io == NULL) {
        if (!s_bus_ready) {
            spi_bus_config_t bus = {
                .sclk_io_num = PIN_SCL,
                .mosi_io_num = PIN_SDA,
                .miso_io_num = -1,
                .quadwp_io_num = -1,
                .quadhd_io_num = -1,
                .max_transfer_sz = BAND_BYTES,
            };
            CHECK(spi_bus_initialize(SPI_HOST_ID, &bus, SPI_DMA_CH_AUTO));
            s_bus_ready = true;
        }

        esp_lcd_panel_io_spi_config_t io_cfg = {
            .cs_gpio_num = PIN_CS,
            .dc_gpio_num = PIN_DC,
            .spi_mode = 0,
            .pclk_hz = clock_hz,
            .trans_queue_depth = 4,
            .lcd_cmd_bits = 8,
            .lcd_param_bits = 8,
        };
        esp_err_t err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI_HOST_ID, &io_cfg, &s_io);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Não foi possível ligar a tela ao SPI: %s", esp_err_to_name(err));
            s_io = NULL;
            return err;
        }
        s_clock_hz = clock_hz;
    }

    hardware_reset();
    CHECK(send(CMD_SLPOUT, NULL, 0));
    vTaskDelay(pdMS_TO_TICKS(120));
    if (!s_orient_loaded) {
        s_orient_loaded = true;
        nvs_handle_t h;
        uint8_t v = 0;
        if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) == ESP_OK) {
            if (nvs_get_u8(h, NVS_KEY_FLIP, &v) == ESP_OK) {
                s_pins_down = v != 0;
            }
            nvs_close(h);
        }
    }
    CHECK(send(CMD_MADCTL, (const uint8_t[]){s_pins_down ? ORIENT_PINS_DOWN : ORIENT_PINS_UP}, 1));
    CHECK(send(CMD_COLMOD, (const uint8_t[]){COLMOD_16}, 1));
    for (size_t i = 0; i < sizeof(s_init_cmds) / sizeof(s_init_cmds[0]); i++) {
        CHECK(send(s_init_cmds[i].cmd, s_init_cmds[i].data, s_init_cmds[i].len));
    }
    CHECK(send(CMD_INVON, NULL, 0));  // este painel mostra as cores invertidas sem isso
    CHECK(send(CMD_DISPON, NULL, 0));
    vTaskDelay(pdMS_TO_TICKS(20));
    s_ready = true;
    ESP_LOGI(TAG, "Tela iniciada.");
    return ESP_OK;
}

esp_err_t display_set_pins_down(bool pins_down)
{
    s_pins_down = pins_down;
    s_orient_loaded = true;
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_u8(h, NVS_KEY_FLIP, pins_down ? 1 : 0);
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    }
    if (s_ready) {
        // Vale para o que for desenhado daqui em diante.
        esp_err_t e = send(CMD_MADCTL, (const uint8_t[]){pins_down ? ORIENT_PINS_DOWN : ORIENT_PINS_UP}, 1);
        if (err == ESP_OK) {
            err = e;
        }
    }
    return err;
}

bool display_get_pins_down(void)
{
    return s_pins_down;
}

bool display_is_ready(void)
{
    return s_ready;
}

static int clamp(int v, int max)
{
    return v < 0 ? 0 : (v > max ? max : v);
}

// Escolhe a área da tela que recebe os próximos pixels: colunas x0..x1-1 e
// linhas y0..y1-1. Espera o envio anterior terminar.
static esp_err_t set_window(int x0, int y0, int x1, int y1)
{
    int last_x = x1 - 1;
    int last_y = y1 - 1;
    uint8_t cols[4] = {(uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF), (uint8_t)(last_x >> 8), (uint8_t)(last_x & 0xFF)};
    uint8_t lines[4] = {(uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF), (uint8_t)(last_y >> 8), (uint8_t)(last_y & 0xFF)};
    esp_err_t err = send(CMD_CASET, cols, sizeof(cols));
    if (err == ESP_OK) {
        err = send(CMD_RASET, lines, sizeof(lines));
    }
    return err;
}

esp_err_t display_send_pixels(int x0, int y0, int x1, int y1, const uint8_t *pixels)
{
    esp_err_t err = set_window(x0, y0, x1, y1);
    if (err == ESP_OK) {
        err = esp_lcd_panel_io_tx_color(s_io, CMD_RAMWR, pixels, (size_t)(x1 - x0) * (y1 - y0) * 2);
    }
    return err;
}

void display_wait(void)
{
    // O envio das cores roda em segundo plano: um comando vazio espera ele terminar.
    esp_lcd_panel_io_tx_param(s_io, -1, NULL, 0);
}

uint8_t *display_alloc_color(size_t pixels, uint16_t color)
{
    uint8_t *buf = heap_caps_malloc(pixels * 2, MALLOC_CAP_DMA);
    if (buf != NULL) {
        // A tela recebe cada pixel com o byte mais alto primeiro.
        for (size_t i = 0; i < pixels * 2; i += 2) {
            buf[i] = (uint8_t)(color >> 8);
            buf[i + 1] = (uint8_t)(color & 0xFF);
        }
    }
    return buf;
}

esp_err_t display_fill_rect(int x_start, int y_start, int x_end, int y_end, uint16_t color)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    x_start = clamp(x_start, DISPLAY_WIDTH);
    x_end = clamp(x_end, DISPLAY_WIDTH);
    y_start = clamp(y_start, DISPLAY_HEIGHT);
    y_end = clamp(y_end, DISPLAY_HEIGHT);
    if (x_start >= x_end || y_start >= y_end) {
        return ESP_OK;
    }
    uint8_t *band = display_alloc_color(BAND_BYTES / 2, color);
    if (band == NULL) {
        return ESP_ERR_NO_MEM;
    }
    int width = x_end - x_start;
    int band_rows = BAND_BYTES / 2 / width;
    esp_err_t err = ESP_OK;
    for (int y = y_start; y < y_end && err == ESP_OK; y += band_rows) {
        int rows = y_end - y < band_rows ? y_end - y : band_rows;
        err = display_send_pixels(x_start, y, x_end, y + rows, band);
    }
    display_wait();
    heap_caps_free(band);
    return err;
}

esp_err_t display_fill_rows(int y_start, int y_end, uint16_t color)
{
    return display_fill_rect(0, y_start, DISPLAY_WIDTH, y_end, color);
}

static int isqrt(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v) {
        r++;
    }
    return r;
}

// Pinta um trecho de uma linha, de x0 até x1 inclusive, cortado na tela.
static esp_err_t span(const uint8_t *row, int x0, int x1, int y)
{
    x0 = clamp(x0, DISPLAY_WIDTH);
    x1 = clamp(x1 + 1, DISPLAY_WIDTH);
    if (x0 >= x1 || y < 0 || y >= DISPLAY_HEIGHT) {
        return ESP_OK;
    }
    return display_send_pixels(x0, y, x1, y + 1, row);
}

esp_err_t display_draw_ring(int cx, int cy, int outer_radius, int inner_radius, uint16_t color)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    if (outer_radius <= 0) {
        return ESP_OK;
    }
    uint8_t *row = display_alloc_color(DISPLAY_WIDTH, color);
    if (row == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = ESP_OK;
    int ro2 = outer_radius * outer_radius;
    int ri2 = inner_radius > 0 ? inner_radius * inner_radius : -1;
    for (int dy = -outer_radius; dy <= outer_radius && err == ESP_OK; dy++) {
        int outer = isqrt(ro2 - dy * dy);
        if (ri2 >= 0 && dy * dy <= ri2) {
            int inner = isqrt(ri2 - dy * dy);
            err = span(row, cx - outer, cx - inner - 1, cy + dy);
            if (err == ESP_OK) {
                err = span(row, cx + inner + 1, cx + outer, cy + dy);
            }
        } else {
            err = span(row, cx - outer, cx + outer, cy + dy);
        }
    }
    display_wait();
    heap_caps_free(row);
    return err;
}

esp_err_t display_fill_circle(int cx, int cy, int radius, uint16_t color)
{
    return display_draw_ring(cx, cy, radius, 0, color);
}

esp_err_t display_fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t *row = display_alloc_color(DISPLAY_WIDTH, color);
    if (row == NULL) {
        return ESP_ERR_NO_MEM;
    }
    int xs[3] = {x0, x1, x2};
    int ys[3] = {y0, y1, y2};
    int top = ys[0] < ys[1] ? (ys[0] < ys[2] ? ys[0] : ys[2]) : (ys[1] < ys[2] ? ys[1] : ys[2]);
    int bottom = ys[0] > ys[1] ? (ys[0] > ys[2] ? ys[0] : ys[2]) : (ys[1] > ys[2] ? ys[1] : ys[2]);
    esp_err_t err = ESP_OK;
    for (int y = top; y <= bottom && err == ESP_OK; y++) {
        // Onde cada lado do triângulo cruza esta linha (no meio do pixel).
        int lo = DISPLAY_WIDTH * 4;
        int hi = -DISPLAY_WIDTH * 4;
        for (int e = 0; e < 3; e++) {
            int ax = xs[e], ay = ys[e], bx = xs[(e + 1) % 3], by = ys[(e + 1) % 3];
            if (ay == by) {
                if (y == ay) {
                    lo = ax < lo ? ax : lo;
                    lo = bx < lo ? bx : lo;
                    hi = ax > hi ? ax : hi;
                    hi = bx > hi ? bx : hi;
                }
                continue;
            }
            if ((y < ay && y < by) || (y > ay && y > by)) {
                continue;
            }
            int x = ax + (bx - ax) * (y - ay) / (by - ay);
            lo = x < lo ? x : lo;
            hi = x > hi ? x : hi;
        }
        if (lo <= hi) {
            err = span(row, lo, hi, y);
        }
    }
    display_wait();
    heap_caps_free(row);
    return err;
}

esp_err_t display_draw_arc(int cx, int cy, int outer_radius, int inner_radius, int start_deg, int sweep_deg,
                           uint16_t color)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    if (sweep_deg <= 0 || outer_radius <= 0) {
        return ESP_OK;
    }
    if (sweep_deg >= 360) {
        return display_draw_ring(cx, cy, outer_radius, inner_radius, color);
    }
    uint8_t *row = display_alloc_color(DISPLAY_WIDTH, color);
    if (row == NULL) {
        return ESP_ERR_NO_MEM;
    }
    start_deg = ((start_deg % 360) + 360) % 360;
    int ro2 = outer_radius * outer_radius;
    int ri2 = inner_radius > 0 ? inner_radius * inner_radius : -1;
    esp_err_t err = ESP_OK;
    for (int dy = -outer_radius; dy <= outer_radius && err == ESP_OK; dy++) {
        int outer = isqrt(ro2 - dy * dy);
        int run_start = 0;
        bool in_run = false;
        for (int dx = -outer; dx <= outer + 1 && err == ESP_OK; dx++) {
            bool inside = false;
            if (dx <= outer && !(ri2 >= 0 && dx * dx + dy * dy <= ri2)) {
                // Ângulo a partir de cima, no sentido horário (y cresce para baixo).
                float deg = atan2f((float)dx, (float)-dy) * 57.29578f;
                int a = (int)(deg < 0 ? deg + 360.0f : deg);
                inside = ((a - start_deg + 360) % 360) < sweep_deg;
            }
            if (inside && !in_run) {
                in_run = true;
                run_start = dx;
            } else if (!inside && in_run) {
                in_run = false;
                err = span(row, cx + run_start, cx + dx - 1, cy + dy);
            }
        }
    }
    display_wait();
    heap_caps_free(row);
    return err;
}

static volatile bool s_test_screen;

bool display_test_screen(void)
{
    return s_test_screen;
}

void display_clear_test_screen(void)
{
    s_test_screen = false;
}

void display_mark_test_screen(void)
{
    s_test_screen = true;
}

esp_err_t display_fill(uint16_t color)
{
    return display_fill_rows(0, DISPLAY_HEIGHT, color);
}
