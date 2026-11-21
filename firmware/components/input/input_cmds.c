// Comando de teste dos botões (Parte 3).
//
//   input_test [segundos]   mostra os eventos dos botões: clique, duplo clique e segurar

#include <stdio.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dev_console.h"
#include "input.h"

static int cmd_input_test(int argc, char **argv)
{
    long seconds = 30;
    if (argc == 2) {
        char *end = NULL;
        seconds = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || seconds < 5 || seconds > 300) {
            printf("Uso: input_test [segundos, de 5 a 300]\n");
            return 1;
        }
    } else if (argc > 2) {
        printf("Uso: input_test [segundos]\n");
        return 1;
    }

    printf("Por %ld s, em cada botão (direita, esquerda, cima, baixo e o clique do giratório):\n"
           "  - um clique;\n"
           "  - um duplo clique (dois cliques rápidos);\n"
           "  - segure por 1 s.\n\n", seconds);
    fflush(stdout);
    input_flush();

    uint32_t counts[INPUT_BTN_COUNT][3] = {{0}};
    TickType_t end = xTaskGetTickCount() + pdMS_TO_TICKS(seconds * 1000);
    while ((int32_t)(end - xTaskGetTickCount()) > 0) {
        input_event_t evt;
        if (input_get_event(&evt, 100)) {
            counts[evt.button][evt.type]++;
            printf("%-20s %s\n", input_button_name(evt.button), input_event_name(evt.type));
            fflush(stdout);
        }
    }

    printf("\nResumo:              clique  duplo  segurou\n");
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        printf("%-20s %6lu %6lu %8lu%s\n", input_button_name((input_button_t)i),
               (unsigned long)counts[i][INPUT_EVT_CLICK], (unsigned long)counts[i][INPUT_EVT_DOUBLE_CLICK],
               (unsigned long)counts[i][INPUT_EVT_LONG_PRESS],
               (counts[i][0] && counts[i][1] && counts[i][2]) ? "   ok" : "");
    }
    printf("\nUm clique que vira duplo clique (ou o contrário) é questão de tempo: o duplo\n"
           "clique precisa do segundo aperto em até %d ms. Me diga se ficou difícil acertar.\n",
           INPUT_DOUBLE_CLICK_MS);
    return 0;
}

esp_err_t input_register_commands(void)
{
    static const esp_console_cmd_t cmd = {
        .command = "input_test",
        .hint = "[segundos]",
        .help = "Mostra os eventos dos botões: clique, duplo clique e segurar (padrão: 30 s)",
        .func = &cmd_input_test,
    };
    return dev_console_register(&cmd);
}
