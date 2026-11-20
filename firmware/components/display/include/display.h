// Tela redonda GC9A01, 240 × 240 (Parte 3).
//
// Por enquanto, só o básico para testar a ligação: iniciar a tela e pintá-la
// de uma cor. Texto e formas entram na subparte 3.4.
//
// Uso:
//   1. display_init() liga o barramento SPI (HSPI) e inicia a tela.
//   2. display_fill() e display_fill_rows() pintam a tela.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_WIDTH  240
#define DISPLAY_HEIGHT 240

// Cores em RGB565.
#define DISPLAY_BLACK  0x0000
#define DISPLAY_WHITE  0xFFFF
#define DISPLAY_RED    0xF800
#define DISPLAY_GREEN  0x07E0
#define DISPLAY_BLUE   0x001F

// Liga o barramento SPI e inicia a tela. Chamar de novo não faz nada.
esp_err_t display_init(void);

// Inicia (ou reinicia) a tela com outra velocidade do SPI, em Hz. Serve para
// testar se fios longos estão estragando o sinal.
esp_err_t display_init_clock(uint32_t clock_hz);
bool display_is_ready(void);

// Pinta a tela inteira de uma cor.
esp_err_t display_fill(uint16_t color);

// Pinta as linhas de y_start até y_end - 1 de uma cor.
esp_err_t display_fill_rows(int y_start, int y_end, uint16_t color);

// Pinta o retângulo de (x_start, y_start) até (x_end - 1, y_end - 1).
esp_err_t display_fill_rect(int x_start, int y_start, int x_end, int y_end, uint16_t color);

// Registra o comando de teste lcd_test. Chame depois de dev_console_init().
esp_err_t display_register_commands(void);

#ifdef __cplusplus
}
#endif
