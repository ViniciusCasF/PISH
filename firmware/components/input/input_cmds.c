// Comando de teste dos botões e do botão giratório (Parte 3).
//
//   input_test [segundos]   mostra os eventos: clique, duplo clique, segurar e giro

#include <stdio.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dev_console.h"
#include "input.h"

static volatile bool s_test_running;

bool input_test_running(void)
{
    return s_test_running;
}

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

    printf("Por %ld s:\n"
           "  - em cada botão (direita, esquerda, cima, baixo, liga/desliga, volume + e volume -):\n"
           "    um clique e segure por 1 s;\n"
           "  - gire o giratório 5 cliques no sentido horário e 5 no anti-horário.\n\n", seconds);
    fflush(stdout);
    s_test_running = true;
    vTaskDelay(pdMS_TO_TICKS(150));  // a interface para de ler os eventos
    input_flush();

    uint32_t counts[INPUT_BTN_COUNT][3] = {{0}};
    int turn_cw = 0;
    int turn_ccw = 0;
    int position = 0;
    TickType_t end = xTaskGetTickCount() + pdMS_TO_TICKS(seconds * 1000);
    while ((int32_t)(end - xTaskGetTickCount()) > 0) {
        input_event_t evt;
        if (!input_get_event(&evt, 100)) {
            continue;
        }
        if (evt.type == INPUT_EVT_TURN) {
            position += evt.turn;
            if (evt.turn > 0) {
                turn_cw += evt.turn;
            } else {
                turn_ccw -= evt.turn;
            }
            printf("%-20s %+d (%s), posição %+d\n", "giratório", evt.turn,
                   evt.turn > 0 ? "horário" : "anti-horário", position);
        } else {
            counts[evt.button][evt.type]++;
            printf("%-20s %s\n", input_button_name(evt.button), input_event_name(evt.type));
        }
        fflush(stdout);
    }

    s_test_running = false;

    printf("\nResumo:              clique  segurou\n");
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        uint32_t clicks = counts[i][INPUT_EVT_CLICK] + counts[i][INPUT_EVT_DOUBLE_CLICK];
        printf("%-20s %6lu %8lu%s\n", input_button_name((input_button_t)i), (unsigned long)clicks,
               (unsigned long)counts[i][INPUT_EVT_LONG_PRESS],
               (clicks && counts[i][INPUT_EVT_LONG_PRESS]) ? "   ok" : "");
    }
    printf("%-20s %d cliques no sentido horário, %d no anti-horário%s\n", "giratório", turn_cw, turn_ccw,
           (turn_cw && turn_ccw) ? "   ok" : "");
    printf("\nCada clique do giro deve contar 1. Se um clique contou 2, ou 2 cliques contaram 1,\n"
           "me avise: o número de passos por clique é ajustável.\n");
    return 0;
}

esp_err_t input_register_commands(void)
{
    static const esp_console_cmd_t cmd = {
        .command = "input_test",
        .hint = "[segundos]",
        .help = "Mostra os eventos dos botões (clique e segurar) e do giro do giratório (padrão: 30 s)",
        .func = &cmd_input_test,
    };
    return dev_console_register(&cmd);
}
