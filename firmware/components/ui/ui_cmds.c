// Comando de teste da interface (Parte 3).
//
//   ui [on|off]   liga ou desliga a interface (desligada, a tela fica livre para os testes)

#include <stdio.h>
#include <string.h>

#include "dev_console.h"
#include "ui.h"

static int cmd_ui(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "on") == 0) {
        ui_set_enabled(true);
    } else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        ui_set_enabled(false);
    } else if (argc != 1) {
        printf("Uso: ui [on|off]\n");
        return 1;
    }
    printf("Interface %s.\n", ui_is_enabled() ? "ligada: os botões controlam a música"
                                              : "desligada: os botões e a tela ficam livres para os testes");
    return 0;
}

esp_err_t ui_register_commands(void)
{
    static const esp_console_cmd_t cmd = {
        .command = "ui",
        .hint = "[on|off]",
        .help = "Liga ou desliga a interface (botões controlando a música e tela \"Tocando\")",
        .func = &cmd_ui,
    };
    return dev_console_register(&cmd);
}
