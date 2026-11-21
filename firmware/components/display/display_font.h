// Formato das fontes da tela (gerado por firmware/tools/make_fonts.py).

#pragma once

#include <stdint.h>

#include "display.h"  // typedef display_font_t

typedef struct {
    uint16_t code;    // caractere Unicode
    uint8_t w, h;     // tamanho do desenho, em pixels
    int8_t x, y;      // posição do desenho: x a partir do cursor, y a partir do topo da linha
    uint8_t advance;  // quanto o cursor anda depois desta letra
    uint32_t offset;  // início do desenho em bitmap (4 bits por pixel, 2 pixels por byte)
} display_glyph_t;

struct display_font {
    uint8_t line_height;
    uint16_t count;
    const display_glyph_t *glyphs;  // em ordem de code
    const uint8_t *bitmap;
};
