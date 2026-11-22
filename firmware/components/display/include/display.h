// Tela redonda GC9A01, 240 × 240 (Parte 3).
//
// Desenha direto na tela, sem guardar a imagem inteira na memória (240 × 240
// × 2 = 115 KB, mais do que sobra com o Bluetooth): cada texto ou forma é
// montado num buffer pequeno e enviado pelo SPI.
//
// Uso:
//   1. display_init() liga o barramento SPI (HSPI) e inicia a tela.
//   2. display_fill(), display_fill_rect(), display_fill_circle(),
//      display_draw_ring() e display_text() desenham.
//
// A tela é redonda: só aparece o que estiver dentro do círculo de raio 120
// em volta do centro (120, 120).

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_WIDTH  240
#define DISPLAY_HEIGHT 240

// Cor em RGB565 a partir de vermelho, verde e azul de 0 a 255.
#define DISPLAY_RGB(r, g, b) \
    ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

// Cores em RGB565.
#define DISPLAY_BLACK  0x0000
#define DISPLAY_WHITE  0xFFFF
#define DISPLAY_RED    0xF800
#define DISPLAY_GREEN  0x07E0
#define DISPLAY_BLUE   0x001F

// Posição da tela: com os pinos do módulo para cima (padrão) ou para baixo
// (a imagem gira 180°). Fica salva na NVS e vale para o próximo desenho.
esp_err_t display_set_pins_down(bool pins_down);
bool display_get_pins_down(void);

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

// Círculo cheio e anel (círculo com furo), com centro em (cx, cy).
esp_err_t display_fill_circle(int cx, int cy, int radius, uint16_t color);
esp_err_t display_draw_ring(int cx, int cy, int outer_radius, int inner_radius, uint16_t color);

// Triângulo cheio com os três cantos dados.
esp_err_t display_fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color);

// Pedaço de um anel: começa em start_deg (0° = em cima, no sentido horário)
// e anda sweep_deg graus no sentido horário.
esp_err_t display_draw_arc(int cx, int cy, int outer_radius, int inner_radius, int start_deg, int sweep_deg,
                           uint16_t color);

// Os comandos de teste (lcd_test, lcd_demo, lcd_girar) marcam que a tela está
// com um desenho de teste. A interface não redesenha por cima até alguém
// apertar um botão (ela chama display_clear_test_screen()).
bool display_test_screen(void);
void display_clear_test_screen(void);

// Fontes, com os acentos do português. Altura da linha: 19, 27 e 41 pixels.
typedef struct display_font display_font_t;
extern const display_font_t display_font_small;   // 16 px, normal
extern const display_font_t display_font_medium;  // 22 px, negrito
extern const display_font_t display_font_large;   // 34 px, negrito

typedef enum {
    DISPLAY_ALIGN_LEFT,    // x é o começo do texto
    DISPLAY_ALIGN_CENTER,  // x é o meio do texto
    DISPLAY_ALIGN_RIGHT,   // x é o fim do texto
} display_align_t;

int display_font_height(const display_font_t *font);

// Largura do texto (UTF-8) em pixels.
int display_text_width(const display_font_t *font, const char *text);

// Escreve o texto (UTF-8) com o topo da linha em y. O fundo do texto é
// pintado com bg, então dá para escrever por cima do texto anterior sem
// apagar antes. Com max_width > 0, um texto mais largo é cortado com "…".
// Caracteres fora da fonte aparecem como "?".
esp_err_t display_text(int x, int y, const char *text, const display_font_t *font, uint16_t fg,
                       uint16_t bg, display_align_t align, int max_width);

// Pinta a caixa de (x0, y0) até (x1 - 1, y1 - 1) com bg e escreve o texto
// dentro dela, no meio da altura, cortado com "…" se não couber. Tudo vai
// para a tela de uma vez, sem piscar: serve para as linhas das listas.
esp_err_t display_text_box(int x0, int y0, int x1, int y1, const char *text, const display_font_t *font,
                           uint16_t fg, uint16_t bg, display_align_t align);

// Registra os comandos de teste lcd_test, lcd_demo e lcd_girar. Chame depois de dev_console_init().
esp_err_t display_register_commands(void);

#ifdef __cplusplus
}
#endif
