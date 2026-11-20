// Comando de teste da tela (Parte 3).
//
//   lcd_test [lento]   mostra uma sequência de cores para conferir a ligação da
//                      tela; com "lento", usa o SPI a 1 MHz

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dev_console.h"
#include "display.h"

#define STEP_MS 2500

static int cmd_lcd_test(int argc, char **argv)
{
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
    printf("  Agora: metade de CIMA branca e metade de BAIXO vermelha.\n");
    display_fill_rows(0, DISPLAY_HEIGHT / 2, DISPLAY_WHITE);
    display_fill_rows(DISPLAY_HEIGHT / 2, DISPLAY_HEIGHT, DISPLAY_RED);

    printf("\nComo ler:\n"
           "- Cores certas: a tela está ligada direito.\n"
           "- Vermelho e azul trocados, ou cores ao contrário (branco virou preto): a ligação\n"
           "  está certa; me avise para eu ajustar no código.\n"
           "- Tela acesa, mas sem mudar de cor (preta, branca ou chuviscada): a luz recebe\n"
           "  energia, mas os dados não chegam. Confira SCL (14), SDA (13), CS (15), DC (27)\n"
           "  e RST (26), e rode hw_check.\n"
           "- Tela apagada: confira VCC no 3V3 e GND.\n"
           "- Metades trocadas (vermelho em cima): só a posição; ajusto no código.\n");
    return 0;
}

esp_err_t display_register_commands(void)
{
    static const esp_console_cmd_t cmd = {
        .command = "lcd_test",
        .hint = "[lento]",
        .help = "Mostra uma sequência de cores na tela para conferir a ligação (lento: SPI a 1 MHz)",
        .func = &cmd_lcd_test,
    };
    return dev_console_register(&cmd);
}
