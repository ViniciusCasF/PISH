// Teste da montagem (Parte 3).
// Documentação oficial: docs/hardware/README.md, tabela de pinos (seção 4.2).
//
// hw_check: com ninguém mexendo em nada, cada pino é lido com o resistor
// interno puxando para cima e para baixo, e depois cada pino é levado ao GND
// por um instante para ver se outro pino vai junto (fios encostados).
// pins: lê os botões a cada 10 ms e o giratório por interrupção.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "esp_rom_sys.h"

#include "dev_console.h"
#include "display.h"
#include "hw_check.h"
#include "input.h"
#include "storage.h"

// Pinos da tabela de docs/hardware/README.md.
#define PIN_RIGHT   21
#define PIN_LEFT    22
#define PIN_UP      16
#define PIN_DOWN    17
#define PIN_CLICK   4
#define PIN_ENC_A   32
#define PIN_ENC_B   33

typedef enum {
    KIND_BUTTON,      // botão para o GND, com pull-up interno
    KIND_BUTTON_EXT,  // botão para o GND, com resistor de 10 kΩ para o 3V3 (GPIO 34 e 36)
    KIND_ENCODER,     // A ou B do giratório
    KIND_DISPLAY,     // saída para a tela
    KIND_SD,          // fio do cartão
} pin_kind_t;

typedef struct {
    int gpio;
    const char *name;
    pin_kind_t kind;
} pin_info_t;

static const pin_info_t s_pins[] = {
    {PIN_RIGHT, "botão direita", KIND_BUTTON},
    {PIN_LEFT, "botão esquerda", KIND_BUTTON},
    {PIN_UP, "botão cima", KIND_BUTTON},
    {PIN_DOWN, "botão baixo", KIND_BUTTON},
    {PIN_CLICK, "clique do giratório / liga-desliga", KIND_BUTTON},
    {34, "volume +", KIND_BUTTON_EXT},
    {36, "volume -", KIND_BUTTON_EXT},
    {PIN_ENC_A, "giratório A", KIND_ENCODER},
    {PIN_ENC_B, "giratório B", KIND_ENCODER},
    {14, "tela SCL", KIND_DISPLAY},
    {13, "tela SDA", KIND_DISPLAY},
    {15, "tela CS", KIND_DISPLAY},
    {27, "tela DC", KIND_DISPLAY},
    {26, "tela RST", KIND_DISPLAY},
    {18, "cartão CLK", KIND_SD},
    {5, "cartão DO", KIND_SD},     // MISO no GPIO 5 desde 12/12/2026
    {23, "cartão CMD", KIND_SD},
    {19, "cartão D3", KIND_SD},    // CS no GPIO 19 desde 12/12/2026
};
#define PIN_COUNT    (sizeof(s_pins) / sizeof(s_pins[0]))
#define BUTTON_COUNT 7  // os quatro botões, o clique e os dois de volume

static void set_input(const pin_info_t *p, bool pull_up, bool pull_down)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << p->gpio,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = pull_up ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = pull_down ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
}

static int read_settled(const pin_info_t *p)
{
    esp_rom_delay_us(500);  // o resistor interno carrega o fio
    return gpio_get_level(p->gpio);
}

// ---------------------------------------------------------------------------
// hw_check
// ---------------------------------------------------------------------------

static int cmd_hw_check(int argc, char **argv)
{
    // A tela e o cartão, se estiverem funcionando, estão usando os pinos
    // deles pelo SPI: esses ficam de fora.
    bool skip_display = display_is_ready();
    bool skip_sd = storage_is_mounted();
    const pin_info_t *pins[PIN_COUNT];
    size_t count = 0;
    for (size_t i = 0; i < PIN_COUNT; i++) {
        if ((s_pins[i].kind == KIND_DISPLAY && skip_display) || (s_pins[i].kind == KIND_SD && skip_sd) ||
            s_pins[i].kind == KIND_BUTTON_EXT) {  // sem resistor interno: conferidos à parte
            continue;
        }
        pins[count++] = &s_pins[i];
    }

    int high_with_pullup[PIN_COUNT];
    int high_with_pulldown[PIN_COUNT];
    bool can_drive[PIN_COUNT];
    int problems = 0;

    input_pause(true);  // os botões ficam com este teste até o fim
    printf("Não encoste nos botões nem no giratório durante o teste.\n\n");
    fflush(stdout);  // mostra na hora o que já foi escrito
    vTaskDelay(pdMS_TO_TICKS(500));

    // 1. Cada pino sozinho, puxado para cima e depois para baixo.
    for (size_t i = 0; i < count; i++) {
        set_input(pins[i], true, false);
    }
    for (size_t i = 0; i < count; i++) {
        high_with_pullup[i] = read_settled(pins[i]);
    }
    for (size_t i = 0; i < count; i++) {
        set_input(pins[i], false, true);
    }
    for (size_t i = 0; i < count; i++) {
        high_with_pulldown[i] = read_settled(pins[i]);
    }
    for (size_t i = 0; i < count; i++) {
        set_input(pins[i], true, false);
    }

    for (size_t i = 0; i < count; i++) {
        const pin_info_t *p = pins[i];
        // Só leva ao GND um pino que não esteja preso no 3V3 (nem tenha um
        // resistor para o 3V3), para nunca fazer um curto.
        can_drive[i] = high_with_pullup[i] && !high_with_pulldown[i];

        if (!high_with_pullup[i]) {
            problems++;
            switch (p->kind) {
            case KIND_BUTTON:
            case KIND_BUTTON_EXT:  // não entram aqui (conferidos à parte)
                printf("GPIO %2d (%s): lê \"apertado\" sem ninguém apertar. O fio está no GND, ou o\n"
                       "         botão está em dois pinos que já se tocam por dentro (gire o botão 90°).\n",
                       p->gpio, p->name);
                break;
            case KIND_ENCODER:
                printf("GPIO %2d (%s): está no GND. Pode ser só a posição do giratório: gire um\n"
                       "         clique e rode hw_check de novo. Se continuar, o fio está no GND.\n",
                       p->gpio, p->name);
                break;
            case KIND_DISPLAY:
            case KIND_SD:
                printf("GPIO %2d (%s): está ligado no GND.\n", p->gpio, p->name);
                break;
            }
        } else if (high_with_pulldown[i] && (p->kind == KIND_BUTTON || p->kind == KIND_ENCODER)) {
            problems++;
            printf("GPIO %2d (%s): está ligado no 3V3. O outro lado do botão ou o pino do meio\n"
                   "         do giratório deve ir no GND.\n",
                   p->gpio, p->name);
        }
    }

    // 2. Fios encostados: leva um pino ao GND e vê quem vai junto.
    for (size_t i = 0; i < count; i++) {
        if (!can_drive[i]) {
            continue;
        }
        gpio_set_level(pins[i]->gpio, 0);
        gpio_set_direction(pins[i]->gpio, GPIO_MODE_INPUT_OUTPUT);
        esp_rom_delay_us(500);
        for (size_t j = 0; j < count; j++) {
            if (j == i || !high_with_pullup[j]) {
                continue;
            }
            if (gpio_get_level(pins[j]->gpio) == 0 && (j > i || !can_drive[j])) {
                problems++;
                printf("GPIO %2d (%s) e GPIO %2d (%s): estão ligados entre si.\n"
                       "         Os fios estão na mesma fileira da protoboard ou encostados.\n",
                       pins[i]->gpio, pins[i]->name, pins[j]->gpio, pins[j]->name);
            }
        }
        set_input(pins[i], true, false);
    }

    for (size_t i = 0; i < count; i++) {
        gpio_reset_pin(pins[i]->gpio);
    }

    // 3. Botões de volume: o resistor de 10 kΩ deixa o pino em 1, parado.
    for (size_t i = 0; i < PIN_COUNT; i++) {
        const pin_info_t *p = &s_pins[i];
        if (p->kind != KIND_BUTTON_EXT) {
            continue;
        }
        set_input(p, false, false);
        int ones = 0;
        for (int n = 0; n < 50; n++) {
            ones += gpio_get_level(p->gpio);
            esp_rom_delay_us(1000);
        }
        if (ones == 0) {
            problems++;
            printf("GPIO %2d (%s): lê \"apertado\" sem ninguém apertar. O fio está no GND, ou o\n"
                   "         botão está em dois pinos que já se tocam por dentro (gire o botão 90°).\n",
                   p->gpio, p->name);
        } else if (ones < 50) {
            problems++;
            printf("GPIO %2d (%s): muda sozinho. Falta o resistor de 10 kΩ para o 3V3 (R6/R7).\n",
                   p->gpio, p->name);
        }
    }

    printf("\n");
    if (problems == 0) {
        printf("Nenhum fio no GND, no 3V3 ou encostado em outro.\n");
    } else {
        printf("%d problema(s) encontrado(s). Desligue o USB antes de mexer nos fios.\n", problems);
    }
    if (skip_display) {
        printf("Os fios da tela ficaram de fora: a tela está ligada (e funcionando) pela interface.\n");
    }
    if (skip_sd) {
        printf("Cartão: %s; os fios dele ficaram de fora.\n",
               storage_card_ok() ? "montado e respondendo" : "montado, mas não responde");
    } else {
        printf("Cartão: não montado. Os fios dele entraram no teste acima; se nenhum problema\n"
               "apareceu, confira o 3V e o GND do módulo, o cartão encaixado e cada fio com o\n"
               "multímetro (um fio solto não aparece aqui). Depois, sd_mount.\n");
    }
    printf("\nEste teste não acha fio solto nem todos os fios encostados da tela: para isso, rode\n"
           "pins (botões e giratório) e lcd_test (tela).\n");
    input_pause(false);
    return 0;
}

// ---------------------------------------------------------------------------
// pins
// ---------------------------------------------------------------------------

#define POLL_MS        10
#define STABLE_READS   2      // 20 ms iguais: fim do repique do botão
#define NOISE_CHANGES  30     // mudanças num segundo que só um fio solto explica

typedef struct {
    const pin_info_t *pin;
    int stable;               // 1 = solto, 0 = apertado
    int last_raw;
    int same_reads;
    uint32_t presses;
    uint32_t raw_changes;     // no último segundo
    bool noisy;
    bool always_pressed;
} button_t;

// Giratório: lido por interrupção, para não perder passos girando rápido.
static volatile int32_t s_steps_plus;
static volatile int32_t s_steps_minus;
static volatile uint32_t s_invalid;
static volatile uint32_t s_edges_a;
static volatile uint32_t s_edges_b;
static volatile uint8_t s_enc_state;

static void encoder_isr(void *arg)
{
    // Tabela de quadratura: estado anterior (A, B) para o novo.
    static const int8_t table[16] = {
        0, +1, -1, 2,
        -1, 0, 2, +1,
        +1, 2, 0, -1,
        2, -1, +1, 0,
    };
    uint8_t now = (uint8_t)((gpio_get_level(PIN_ENC_A) << 1) | gpio_get_level(PIN_ENC_B));
    uint8_t prev = s_enc_state;
    if ((now ^ prev) & 2) {
        s_edges_a++;
    }
    if ((now ^ prev) & 1) {
        s_edges_b++;
    }
    int8_t move = table[(prev << 2) | now];
    if (move == 1) {
        s_steps_plus++;
    } else if (move == -1) {
        s_steps_minus++;
    } else if (move == 2) {
        s_invalid++;  // A e B mudaram juntos
    }
    s_enc_state = now;
}

static int cmd_pins(int argc, char **argv)
{
    long seconds = 30;
    if (argc == 2) {
        char *end = NULL;
        seconds = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || seconds < 5 || seconds > 300) {
            printf("Uso: pins [segundos, de 5 a 300]\n");
            return 1;
        }
    } else if (argc > 2) {
        printf("Uso: pins [segundos]\n");
        return 1;
    }

    input_pause(true);  // os botões ficam com este teste até o fim
    button_t buttons[BUTTON_COUNT];
    size_t nbuttons = 0;
    for (size_t i = 0; i < PIN_COUNT; i++) {
        if ((s_pins[i].kind == KIND_BUTTON || s_pins[i].kind == KIND_BUTTON_EXT) && nbuttons < BUTTON_COUNT) {
            set_input(&s_pins[i], s_pins[i].kind == KIND_BUTTON, false);
            buttons[nbuttons] = (button_t){.pin = &s_pins[i], .stable = 1, .last_raw = 1};
            nbuttons++;
        }
    }

    // Giratório com interrupção nos dois fios.
    gpio_config_t enc = {
        .pin_bit_mask = (1ULL << PIN_ENC_A) | (1ULL << PIN_ENC_B),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&enc);
    esp_rom_delay_us(500);
    s_steps_plus = s_steps_minus = 0;
    s_invalid = s_edges_a = s_edges_b = 0;
    s_enc_state = (uint8_t)((gpio_get_level(PIN_ENC_A) << 1) | gpio_get_level(PIN_ENC_B));
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {  // INVALID_STATE: já instalado
        printf("Não foi possível ligar a interrupção do giratório: %s\n", esp_err_to_name(err));
        input_pause(false);
        return 1;
    }
    gpio_isr_handler_add(PIN_ENC_A, encoder_isr, NULL);
    gpio_isr_handler_add(PIN_ENC_B, encoder_isr, NULL);

    for (size_t i = 0; i < nbuttons; i++) {
        buttons[i].stable = buttons[i].last_raw = gpio_get_level(buttons[i].pin->gpio);
        buttons[i].always_pressed = buttons[i].stable == 0;
    }

    printf("Por %ld s: aperte cada botão (direita, esquerda, cima, baixo, liga/desliga, volume + e\n"
           "volume -) e gire o giratório para a direita (sentido horário) e depois para a esquerda.\n\n", seconds);

    int32_t shown_steps = 0;
    uint32_t ticks = (uint32_t)(seconds * 1000 / POLL_MS);
    for (uint32_t t = 1; t <= ticks; t++) {
        fflush(stdout);  // mostra na hora o que já foi escrito
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        for (size_t i = 0; i < nbuttons; i++) {
            button_t *b = &buttons[i];
            int raw = gpio_get_level(b->pin->gpio);
            if (raw != b->last_raw) {
                b->raw_changes++;
                b->same_reads = 0;
                b->last_raw = raw;
            } else if (raw != b->stable && ++b->same_reads >= STABLE_READS) {
                b->stable = raw;
                if (raw == 0) {
                    b->presses++;
                    printf("GPIO %2d (%s): apertou\n", b->pin->gpio, b->pin->name);
                } else {
                    b->always_pressed = false;
                    printf("GPIO %2d (%s): soltou\n", b->pin->gpio, b->pin->name);
                }
            }
        }
        if (t % (1000 / POLL_MS) == 0) {
            for (size_t i = 0; i < nbuttons; i++) {
                if (buttons[i].raw_changes >= NOISE_CHANGES && !buttons[i].noisy) {
                    buttons[i].noisy = true;
                    printf("GPIO %2d (%s): muda sozinho, sem parar (fio solto?)\n",
                           buttons[i].pin->gpio, buttons[i].pin->name);
                }
                buttons[i].raw_changes = 0;
            }
        }
        if (t % (200 / POLL_MS) == 0) {
            int32_t steps = s_steps_plus - s_steps_minus;
            if (steps != shown_steps) {
                printf("Giratório: %+ld passos (total %+ld)\n", (long)(steps - shown_steps), (long)steps);
                shown_steps = steps;
            }
        }
    }

    gpio_isr_handler_remove(PIN_ENC_A);
    gpio_isr_handler_remove(PIN_ENC_B);
    for (size_t i = 0; i < PIN_COUNT; i++) {
        if (s_pins[i].kind == KIND_BUTTON || s_pins[i].kind == KIND_BUTTON_EXT || s_pins[i].kind == KIND_ENCODER) {
            gpio_reset_pin(s_pins[i].gpio);  // a tela e o cartão não são mexidos aqui
        }
    }

    printf("\nResumo:\n");
    for (size_t i = 0; i < nbuttons; i++) {
        button_t *b = &buttons[i];
        printf("  GPIO %2d (%s): ", b->pin->gpio, b->pin->name);
        if (b->noisy) {
            printf("PROBLEMA: mudava sozinho. Confira os fios desse botão.\n");
        } else if (b->always_pressed) {
            printf("PROBLEMA: ficou \"apertado\" o tempo todo. Rode hw_check.\n");
        } else if (b->stable == 0) {
            printf("PROBLEMA: apertou e não voltou ao soltar. Confira os fios desse botão.\n");
        } else if (b->presses == 0) {
            printf("PROBLEMA: não respondeu. Confira os dois fios do botão (GPIO %d e GND).\n", b->pin->gpio);
        } else {
            printf("ok (apertou %lu %s)\n", (unsigned long)b->presses, b->presses == 1 ? "vez" : "vezes");
        }
    }

    uint32_t a = s_edges_a, b = s_edges_b, invalid = s_invalid;
    int32_t plus = s_steps_plus, minus = s_steps_minus;
    printf("  Giratório (A no GPIO 32, B no GPIO 33): ");
    if (a == 0 && b == 0) {
        printf("PROBLEMA: não respondeu. Confira o pino do meio no GND e os fios A e B.\n");
    } else if (b == 0) {
        printf("PROBLEMA: só o A mudou. Confira o fio do B (GPIO 33).\n");
    } else if (a == 0) {
        printf("PROBLEMA: só o B mudou. Confira o fio do A (GPIO 32).\n");
    } else if (invalid * 2 > (uint32_t)(plus + minus)) {
        printf("PROBLEMA: A e B mudam juntos. Estão na mesma fileira da protoboard, ou o pino do meio\n"
               "  não está no GND (o GND tem que ir no pino do meio dos três).\n");
    } else if (plus < 4 || minus < 4) {
        printf("respondeu, mas só num sentido (%+ld e %+ld passos). Gire para os dois lados.\n",
               (long)plus, (long)-minus);
    } else {
        printf("ok (%ld passos num sentido e %ld no outro)\n", (long)plus, (long)minus);
    }
    printf("\nSe o giratório deu \"+\" girando para a direita, A e B estão na ordem certa. Se deu \"-\",\n"
           "tudo bem: me avise que eu inverto no código.\n");
    input_pause(false);
    return 0;
}

esp_err_t hw_check_register_commands(void)
{
    static const esp_console_cmd_t commands[] = {
        {.command = "hw_check",
         .help = "Procura fios dos botões, do giratório e da tela no GND, no 3V3 ou encostados",
         .func = &cmd_hw_check},
        {.command = "pins", .hint = "[segundos]",
         .help = "Mostra ao vivo os botões e o giratório, e diz quais responderam (padrão: 30 s)",
         .func = &cmd_pins},
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        esp_err_t err = dev_console_register(&commands[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
