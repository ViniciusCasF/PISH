// Comando de teste da tela (Parte 3).
//
//   lcd_test [lento]   mostra uma sequência de cores para conferir a ligação da
//                      tela; com "lento", usa o SPI a 1 MHz
//   lcd_demo           desenha um exemplo da tela "Tocando": textos com acento,
//                      corte com "…", barra, círculos e anel
//   lcd_girar          gira a imagem 180° (fica salvo)

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dev_console.h"
#include "display.h"
#include "display_priv.h"

#define STEP_MS 2500

static int cmd_lcd_test(int argc, char **argv)
{
    display_mark_test_screen();
    bool slow = argc == 2 && strcmp(argv[1], "lento") == 0;
    if (argc > 2 || (argc == 2 && !slow)) {
        printf("Uso: lcd_test [lento]\n");
        return 1;
    }
    if (slow) {
        printf("SPI a 1 MHz (normal: 20 MHz).\n");
    }
    esp_err_t err = display_init_clock(slow ? 1000000 : 20000000);
    if (err != ESP_OK) {
        printf("A tela não iniciou: %s. Rode hw_check para conferir os fios.\n", esp_err_to_name(err));
        return 1;
    }
    static const struct {
        uint16_t color;
        const char *name;
    } steps[] = {
        {DISPLAY_RED, "VERMELHA"},
        {DISPLAY_GREEN, "VERDE"},
        {DISPLAY_BLUE, "AZUL"},
        {DISPLAY_WHITE, "BRANCA"},
        {DISPLAY_BLACK, "PRETA"},
    };
    printf("Olhe a tela: as cores mudam a cada %d s.\n", STEP_MS / 1000);
    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++) {
        printf("  Agora a tela deve estar %s.\n", steps[i].name);
        err = display_fill(steps[i].color);
        if (err != ESP_OK) {
            printf("Erro ao pintar a tela: %s\n", esp_err_to_name(err));
            return 1;
        }
        fflush(stdout);  // mostra na hora o que já foi escrito
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
    }
    // Posição: cada quarto de uma cor. As cores que aparecem em cima dizem se a
    // imagem está de cabeça para baixo, espelhada ou girada.
    int half_w = DISPLAY_WIDTH / 2;
    int half_h = DISPLAY_HEIGHT / 2;
    display_fill_rect(0, 0, half_w, half_h, DISPLAY_WHITE);
    display_fill_rect(half_w, 0, DISPLAY_WIDTH, half_h, DISPLAY_RED);
    display_fill_rect(0, half_h, half_w, DISPLAY_HEIGHT, DISPLAY_GREEN);
    display_fill_rect(half_w, half_h, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_BLUE);
    printf("  Agora: a tela em quatro partes. O certo é BRANCO em cima à esquerda, VERMELHO\n"
           "  em cima à direita, VERDE embaixo à esquerda e AZUL embaixo à direita.\n"
           "  Se estiver diferente, me diga as cores de cima (esquerda e direita).\n");

    printf("\nComo ler:\n"
           "- Cores certas: a tela está ligada direito.\n"
           "- Vermelho e azul trocados, ou cores ao contrário (branco virou preto): a ligação\n"
           "  está certa; me avise para eu ajustar no código.\n"
           "- Tela acesa, mas sem mudar de cor (preta, branca ou chuviscada): a luz recebe\n"
           "  energia, mas os dados não chegam. Confira SCL (14), SDA (13), CS (15), DC (27)\n"
           "  e RST (26), e rode hw_check.\n"
           "- Tela apagada: confira VCC no 3V3 e GND.\n"
           "- Quatro partes fora do lugar: só a posição; ajusto no código.\n");
    return 0;
}

// Cores do exemplo.
#define BG        DISPLAY_RGB(10, 14, 28)
#define ACCENT    DISPLAY_RGB(255, 120, 40)
#define TEXT      DISPLAY_WHITE
#define MUTED     DISPLAY_RGB(140, 150, 170)
#define TRACK     DISPLAY_RGB(50, 58, 80)

// Exemplo da tela "Tocando", para conferir texto e formas. Os números são de mentira.
static esp_err_t display_demo(void)
{
    display_mark_test_screen();
    esp_err_t err = display_init();
    if (err != ESP_OK) {
        return err;
    }
    const int cx = DISPLAY_WIDTH / 2;
    display_fill(BG);

    display_text(cx, 34, "Tocando · 3 de 12", &display_font_small, MUTED, BG, DISPLAY_ALIGN_CENTER, 0);
    display_text(cx, 62, "Canção do Exílio", &display_font_medium, TEXT, BG, DISPLAY_ALIGN_CENTER, 210);
    display_text(cx, 92, "Uma música com o nome muito comprido demais.mp3", &display_font_small, MUTED, BG,
                 DISPLAY_ALIGN_CENTER, 180);

    // Barra de tempo: 1:23 de 3:20.
    int bar_x0 = 40;
    int bar_x1 = 200;
    int done = bar_x0 + (bar_x1 - bar_x0) * 83 / 200;
    display_fill_rect(bar_x0, 124, done, 128, ACCENT);
    display_fill_rect(done, 124, bar_x1, 128, TRACK);
    display_fill_circle(done, 126, 6, ACCENT);
    display_text(bar_x0, 136, "1:23", &display_font_small, MUTED, BG, DISPLAY_ALIGN_LEFT, 0);
    display_text(bar_x1, 136, "3:20", &display_font_small, MUTED, BG, DISPLAY_ALIGN_RIGHT, 0);

    // Botão de pausa: círculo com duas barras.
    display_fill_circle(cx, 186, 26, ACCENT);
    display_fill_rect(cx - 9, 174, cx - 3, 198, BG);
    display_fill_rect(cx + 3, 174, cx + 9, 198, BG);

    // Anel fino na borda da tela redonda, por último, por cima do fundo dos textos.
    display_draw_ring(cx, cx, 119, 113, TRACK);
    return ESP_OK;
}

static int cmd_lcd_demo(int argc, char **argv)
{
    esp_err_t err = display_demo();
    if (err != ESP_OK) {
        printf("A tela não iniciou: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("Na tela, de cima para baixo:\n"
           "  - \"Tocando · 3 de 12\", pequeno e cinza;\n"
           "  - \"Canção do Exílio\", grande e branco, com o ç e o í certos;\n"
           "  - um nome comprido cortado com \"…\" no fim;\n"
           "  - a barra de tempo laranja até perto da metade, com uma bolinha, e 1:23 e 3:20;\n"
           "  - um círculo laranja com o símbolo de pausa;\n"
           "  - um anel fino na borda.\n"
           "Confira se os círculos estão redondos (não ovais) e se as letras estão nítidas.\n");
    return 0;
}

static int cmd_lcd_girar(int argc, char **argv)
{
    bool pins_down = !display_get_pins_down();
    esp_err_t err = display_set_pins_down(pins_down);
    if (err != ESP_OK) {
        printf("Não foi possível salvar a posição: %s\n", esp_err_to_name(err));
    }
    printf("Imagem certa com os pinos da tela para %s. Fica salvo.\n", pins_down ? "baixo" : "cima");
    if (display_is_ready()) {
        display_demo();  // redesenha na posição nova
    }
    return err == ESP_OK ? 0 : 1;
}

esp_err_t display_register_commands(void)
{
    static const esp_console_cmd_t commands[] = {
        {.command = "lcd_test", .hint = "[lento]",
         .help = "Mostra uma sequência de cores na tela para conferir a ligação (lento: SPI a 1 MHz)",
         .func = &cmd_lcd_test},
        {.command = "lcd_demo",
         .help = "Desenha um exemplo da tela \"Tocando\": textos com acento, barra e círculos",
         .func = &cmd_lcd_demo},
        {.command = "lcd_girar",
         .help = "Gira a imagem da tela 180° (para os pinos da tela para cima ou para baixo). Fica salvo",
         .func = &cmd_lcd_girar},
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        esp_err_t err = dev_console_register(&commands[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
