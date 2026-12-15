// Texto na tela (Parte 3): UTF-8, acentos do português e corte com "…".

#include <string.h>

#include "esp_heap_caps.h"

#include "display.h"
#include "display_font.h"
#include "display_priv.h"

#define MAX_CHARS  96       // caracteres por texto
#define ELLIPSIS   0x2026   // "…"
#define BOX_PADDING 6       // margem do texto dentro da caixa

// Lê o próximo caractere UTF-8. Sequências inválidas viram "?".
static uint32_t next_char(const char **p)
{
    const uint8_t *s = (const uint8_t *)*p;
    uint32_t c = s[0];
    int extra = 0;
    if (c < 0x80) {
        extra = 0;
    } else if ((c & 0xE0) == 0xC0) {
        c &= 0x1F;
        extra = 1;
    } else if ((c & 0xF0) == 0xE0) {
        c &= 0x0F;
        extra = 2;
    } else if ((c & 0xF8) == 0xF0) {
        c &= 0x07;
        extra = 3;
    } else {
        *p += 1;
        return '?';
    }
    for (int i = 1; i <= extra; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            *p += i;
            return '?';
        }
        c = (c << 6) | (s[i] & 0x3F);
    }
    *p += 1 + extra;
    return c;
}

static const display_glyph_t *find_glyph(const display_font_t *font, uint32_t code)
{
    int lo = 0;
    int hi = font->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (font->glyphs[mid].code == code) {
            return &font->glyphs[mid];
        }
        if (font->glyphs[mid].code < code) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return code == '?' ? NULL : find_glyph(font, '?');
}

// Converte o texto em letras da fonte. Devolve quantas.
static int to_glyphs(const display_font_t *font, const char *text, const display_glyph_t **out)
{
    int n = 0;
    while (text != NULL && *text != '\0' && n < MAX_CHARS) {
        const display_glyph_t *g = find_glyph(font, next_char(&text));
        if (g != NULL) {
            out[n++] = g;
        }
    }
    return n;
}

static int advance_sum(const display_glyph_t *const *glyphs, int n)
{
    int w = 0;
    for (int i = 0; i < n; i++) {
        w += glyphs[i]->advance;
    }
    return w;
}

int display_font_height(const display_font_t *font)
{
    return font->line_height;
}

int display_text_width(const display_font_t *font, const char *text)
{
    const display_glyph_t *glyphs[MAX_CHARS];
    return advance_sum(glyphs, to_glyphs(font, text, glyphs));
}

// Mistura de fg e bg em 16 tons, em RGB565.
static void make_palette(uint16_t fg, uint16_t bg, uint16_t palette[16])
{
    int fr = fg >> 11, fgr = (fg >> 5) & 0x3F, fb = fg & 0x1F;
    int br = bg >> 11, bgr = (bg >> 5) & 0x3F, bb = bg & 0x1F;
    for (int a = 0; a < 16; a++) {
        int r = br + (fr - br) * a / 15;
        int g = bgr + (fgr - bgr) * a / 15;
        int b = bb + (fb - bb) * a / 15;
        palette[a] = (uint16_t)((r << 11) | (g << 5) | b);
    }
}

// Corta com "…" até caber em max_width. Devolve quantas letras ficam.
static int fit_glyphs(const display_font_t *font, const display_glyph_t **glyphs, int n, int max_width)
{
    if (max_width <= 0 || advance_sum(glyphs, n) <= max_width) {
        return n;
    }
    const display_glyph_t *dots = find_glyph(font, ELLIPSIS);
    int dots_w = dots != NULL ? dots->advance : 0;
    while (n > 0 && advance_sum(glyphs, n) + dots_w > max_width) {
        n--;
    }
    while (n > 0 && glyphs[n - 1]->code == ' ') {
        n--;  // sem espaço antes das reticências
    }
    if (dots != NULL) {
        glyphs[n++] = dots;
    }
    return n;
}

// Desenha as letras num buffer de width × height pixels, com o cursor
// começando em (pen_x, pen_y), y no topo da linha.
static void draw_glyphs(uint8_t *buf, int width, int height, const display_font_t *font,
                        const display_glyph_t *const *glyphs, int n, int pen_x, int pen_y, const uint16_t palette[16])
{
    int cursor = pen_x;
    for (int i = 0; i < n; i++) {
        const display_glyph_t *g = glyphs[i];
        const uint8_t *bits = font->bitmap + g->offset;
        int row_bytes = (g->w + 1) / 2;
        for (int gy = 0; gy < g->h; gy++) {
            int py = pen_y + g->y + gy;
            if (py < 0 || py >= height) {
                continue;
            }
            for (int gx = 0; gx < g->w; gx++) {
                uint8_t b = bits[gy * row_bytes + gx / 2];
                int a = (gx & 1) ? (b & 0x0F) : (b >> 4);
                int px = cursor + g->x + gx;
                if (a == 0 || px < 0 || px >= width) {
                    continue;
                }
                uint16_t c = palette[a];
                uint8_t *p = buf + ((size_t)py * width + px) * 2;
                p[0] = (uint8_t)(c >> 8);
                p[1] = (uint8_t)(c & 0xFF);
            }
        }
        cursor += g->advance;
    }
}

// Envia o buffer de width × height que começa em (box_x, box_y), cortando o
// que sair da tela.
static esp_err_t send_clipped(const uint8_t *buf, int box_x, int box_y, int width, int height)
{
    int x0 = box_x < 0 ? 0 : box_x;
    int x1 = box_x + width > DISPLAY_WIDTH ? DISPLAY_WIDTH : box_x + width;
    int y0 = box_y < 0 ? 0 : box_y;
    int y1 = box_y + height > DISPLAY_HEIGHT ? DISPLAY_HEIGHT : box_y + height;
    esp_err_t err = ESP_OK;
    if (x0 < x1 && y0 < y1) {
        if (x0 == box_x && x1 == box_x + width) {
            err = display_send_pixels(x0, y0, x1, y1, buf + (size_t)(y0 - box_y) * width * 2);
        } else {
            for (int row = y0; row < y1 && err == ESP_OK; row++) {
                err = display_send_pixels(x0, row, x1, row + 1,
                                          buf + ((size_t)(row - box_y) * width + (x0 - box_x)) * 2);
            }
        }
    }
    display_wait();
    return err;
}

esp_err_t display_text(int x, int y, const char *text, const display_font_t *font, uint16_t fg,
                       uint16_t bg, display_align_t align, int max_width)
{
    if (!display_is_ready()) {
        return ESP_ERR_INVALID_STATE;
    }
    const display_glyph_t *glyphs[MAX_CHARS + 1];
    int n = fit_glyphs(font, glyphs, to_glyphs(font, text, glyphs), max_width);
    if (n == 0) {
        return ESP_OK;
    }

    // Caixa do texto: do começo do cursor até o fim, incluindo letras que
    // passam um pouco para fora (como o "j").
    int left = 0;
    int right = 0;
    int cursor = 0;
    for (int i = 0; i < n; i++) {
        const display_glyph_t *g = glyphs[i];
        if (cursor + g->x < left) {
            left = cursor + g->x;
        }
        int end = cursor + (g->x + g->w > g->advance ? g->x + g->w : g->advance);
        if (end > right) {
            right = end;
        }
        cursor += g->advance;
    }
    int width = right - left;
    int height = font->line_height;
    int origin = x;
    if (align == DISPLAY_ALIGN_CENTER) {
        origin = x - cursor / 2;
    } else if (align == DISPLAY_ALIGN_RIGHT) {
        origin = x - cursor;
    }

    uint8_t *buf = display_alloc_color((size_t)width * height, bg);
    if (buf == NULL) {
        return ESP_ERR_NO_MEM;
    }
    uint16_t palette[16];
    make_palette(fg, bg, palette);
    draw_glyphs(buf, width, height, font, glyphs, n, -left, 0, palette);
    esp_err_t err = send_clipped(buf, origin + left, y, width, height);
    heap_caps_free(buf);
    return err;
}

esp_err_t display_text_box(int x0, int y0, int x1, int y1, const char *text, const display_font_t *font,
                           uint16_t fg, uint16_t bg, display_align_t align)
{
    if (!display_is_ready()) {
        return ESP_ERR_INVALID_STATE;
    }
    int width = x1 - x0;
    int height = y1 - y0;
    if (width <= 0 || height <= 0) {
        return ESP_OK;
    }
    uint8_t *buf = display_alloc_color((size_t)width * height, bg);
    if (buf == NULL) {
        return ESP_ERR_NO_MEM;
    }
    const display_glyph_t *glyphs[MAX_CHARS + 1];
    int n = fit_glyphs(font, glyphs, to_glyphs(font, text, glyphs), width - 2 * BOX_PADDING);
    if (n > 0) {
        int text_w = advance_sum(glyphs, n);
        int pen_x = BOX_PADDING;
        if (align == DISPLAY_ALIGN_CENTER) {
            pen_x = (width - text_w) / 2;
        } else if (align == DISPLAY_ALIGN_RIGHT) {
            pen_x = width - BOX_PADDING - text_w;
        }
        uint16_t palette[16];
        make_palette(fg, bg, palette);
        draw_glyphs(buf, width, height, font, glyphs, n, pen_x, (height - font->line_height) / 2, palette);
    }
    esp_err_t err = send_clipped(buf, x0, y0, width, height);
    heap_caps_free(buf);
    return err;
}
