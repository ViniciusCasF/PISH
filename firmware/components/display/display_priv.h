// Funções internas do componente display, usadas pelo texto (display_text.c).

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

// Envia os pixels (RGB565, byte mais alto primeiro) para o retângulo
// x0..x1-1, y0..y1-1. O envio continua em segundo plano: não mexa no buffer
// antes de display_wait().
esp_err_t display_send_pixels(int x0, int y0, int x1, int y1, const uint8_t *pixels);
void display_wait(void);

// Buffer acessível por DMA com "pixels" pixels de uma cor. Libere com heap_caps_free().
uint8_t *display_alloc_color(size_t pixels, uint16_t color);

// Marca que um comando de teste desenhou na tela (ver display_test_screen()).
void display_mark_test_screen(void);
