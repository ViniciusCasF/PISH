// Botões da pulseira (Parte 3).
// Documentação oficial: docs/hardware/README.md, Parte 3 e tabela de pinos.
//
// Como funciona:
// - A tarefa "input" lê os sete botões a cada 10 ms (o tick do FreeRTOS).
// - Os de volume (GPIO 34 e 36) não têm pull-up interno: dependem do resistor
//   de 10 kΩ para o 3V3 da placa. Sem ele, o pino fica solto e muda sozinho;
//   nesse caso o botão é desligado até reiniciar, com um aviso no log.
//   Ler de tempos em tempos já filtra o repique e não precisa de interrupção.
// - Cada botão passa pela lógica de input_buttons.c, que gera os eventos.
// - O giro é contado pelo PCNT, em hardware, nos quatro passos de cada clique
//   (quadratura): nenhum passo se perde, mesmo girando rápido. A cada 10 ms a
//   tarefa lê o contador e gera um evento com os cliques completos.
// - Os eventos vão para uma fila; quem usa os botões lê com input_get_event().

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_log.h"

#include "input.h"
#include "input_buttons.h"

static const char *TAG = "input";

#define TASK_STACK     3072
#define TASK_PRIORITY  4      // abaixo do player e do Bluetooth
#define QUEUE_LEN      16
#define POLL_TICKS     1      // 10 ms com o tick padrão de 100 Hz

// Pinos da tabela de docs/hardware/README.md. O botão liga o pino ao GND,
// então apertado = nível 0. Os de volume usam o resistor externo.
static const int s_pins[INPUT_BTN_COUNT] = {
    [INPUT_BTN_RIGHT] = 21,
    [INPUT_BTN_LEFT] = 22,
    [INPUT_BTN_UP] = 16,
    [INPUT_BTN_DOWN] = 17,
    [INPUT_BTN_CLICK] = 4,
    [INPUT_BTN_VOL_UP] = 34,
    [INPUT_BTN_VOL_DOWN] = 36,
};

// GPIO 34 a 39: só entrada, sem resistor interno.
static bool has_external_pullup(int button)
{
    return s_pins[button] >= 34;
}

#define NOISE_CHANGES  30   // mudanças num segundo: pino solto (sem o resistor)
#define PIN_ENC_A  32
#define PIN_ENC_B  33

#define PCNT_LIMIT       10000  // o contador vai de -10000 a +10000
// Com A no 32 e B no 33, o contador desce no sentido horário (no pins, que
// usa a outra convenção, o horário deu +4). O sinal é invertido para o
// horário ser positivo.
#define ENC_DIRECTION    (-1)
#define PCNT_GLITCH_NS   10000  // pulsos mais curtos que 10 µs são ruído

static QueueHandle_t s_queue;
static TaskHandle_t s_task;
static button_state_t s_buttons[INPUT_BTN_COUNT];
static volatile bool s_double_click[INPUT_BTN_COUNT];
static volatile uint32_t s_long_ms[INPUT_BTN_COUNT];
static volatile bool s_paused;
static volatile uint32_t s_dropped;
static bool s_disabled[INPUT_BTN_COUNT];      // desligado por mudar sozinho
static uint32_t s_raw_changes[INPUT_BTN_COUNT];
static int s_last_raw[INPUT_BTN_COUNT];
static pcnt_unit_handle_t s_pcnt;
static int s_last_count;   // última leitura do contador
static int s_steps;        // passos que ainda não completaram um clique

static uint32_t now_ms(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static void config_pins(void)
{
    uint64_t mask = (1ULL << PIN_ENC_A) | (1ULL << PIN_ENC_B);
    uint64_t external = 0;
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        if (has_external_pullup(i)) {
            external |= 1ULL << s_pins[i];
        } else {
            mask |= 1ULL << s_pins[i];
        }
    }
    gpio_config_t cfg = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    cfg.pin_bit_mask = external;
    cfg.pull_up_en = GPIO_PULLUP_DISABLE;  // não existe nesses pinos
    gpio_config(&cfg);
}

static bool is_pressed(int button)
{
    return gpio_get_level(s_pins[button]) == 0;
}

static void reset_encoder(void)
{
    if (s_pcnt != NULL) {
        pcnt_unit_clear_count(s_pcnt);
    }
    s_last_count = 0;
    s_steps = 0;
}

static void start_buttons(void)
{
    config_pins();
    vTaskDelay(1);  // o pull-up carrega o fio antes da primeira leitura
    uint32_t now = now_ms();
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        button_init(&s_buttons[i], is_pressed(i), now, s_double_click[i]);
        s_last_raw[i] = gpio_get_level(s_pins[i]);
        s_raw_changes[i] = 0;
    }
    reset_encoder();
}

// Contador de pulsos em quadratura, como no exemplo rotary_encoder do ESP-IDF:
// cada fio conta nas duas bordas, e o nível do outro fio dá o sentido.
static esp_err_t init_encoder(void)
{
    pcnt_unit_config_t unit_cfg = {
        .low_limit = -PCNT_LIMIT,
        .high_limit = PCNT_LIMIT,
    };
    esp_err_t err = pcnt_new_unit(&unit_cfg, &s_pcnt);
    if (err != ESP_OK) {
        return err;
    }
    pcnt_glitch_filter_config_t filter = {.max_glitch_ns = PCNT_GLITCH_NS};
    pcnt_channel_handle_t chan_a = NULL;
    pcnt_channel_handle_t chan_b = NULL;
    pcnt_chan_config_t a_cfg = {.edge_gpio_num = PIN_ENC_A, .level_gpio_num = PIN_ENC_B};
    pcnt_chan_config_t b_cfg = {.edge_gpio_num = PIN_ENC_B, .level_gpio_num = PIN_ENC_A};
    if ((err = pcnt_unit_set_glitch_filter(s_pcnt, &filter)) != ESP_OK ||
        (err = pcnt_new_channel(s_pcnt, &a_cfg, &chan_a)) != ESP_OK ||
        (err = pcnt_new_channel(s_pcnt, &b_cfg, &chan_b)) != ESP_OK ||
        (err = pcnt_channel_set_edge_action(chan_a, PCNT_CHANNEL_EDGE_ACTION_DECREASE,
                                            PCNT_CHANNEL_EDGE_ACTION_INCREASE)) != ESP_OK ||
        (err = pcnt_channel_set_level_action(chan_a, PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                             PCNT_CHANNEL_LEVEL_ACTION_INVERSE)) != ESP_OK ||
        (err = pcnt_channel_set_edge_action(chan_b, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                            PCNT_CHANNEL_EDGE_ACTION_DECREASE)) != ESP_OK ||
        (err = pcnt_channel_set_level_action(chan_b, PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                             PCNT_CHANNEL_LEVEL_ACTION_INVERSE)) != ESP_OK ||
        (err = pcnt_unit_enable(s_pcnt)) != ESP_OK ||
        (err = pcnt_unit_clear_count(s_pcnt)) != ESP_OK ||
        (err = pcnt_unit_start(s_pcnt)) != ESP_OK) {
        return err;
    }
    return ESP_OK;
}

static void send_event(const input_event_t *evt)
{
    if (xQueueSend(s_queue, evt, 0) != pdTRUE) {
        s_dropped++;  // ninguém está lendo os eventos
    }
}

// Lê o contador e gera um evento com os cliques completos do giro. Os passos
// que sobram ficam guardados: um clique só conta quando os 4 passos chegam.
static void poll_encoder(void)
{
    int count = 0;
    if (s_pcnt == NULL || pcnt_unit_get_count(s_pcnt, &count) != ESP_OK) {
        return;
    }
    s_steps += ENC_DIRECTION * (count - s_last_count);
    s_last_count = count;
    if (count > PCNT_LIMIT / 2 || count < -PCNT_LIMIT / 2) {
        pcnt_unit_clear_count(s_pcnt);  // longe do limite do contador
        s_last_count = 0;
    }
    int turns = s_steps / INPUT_STEPS_PER_TURN;  // arredonda para o zero
    if (turns != 0) {
        s_steps -= turns * INPUT_STEPS_PER_TURN;
        input_event_t evt = {.type = INPUT_EVT_TURN, .turn = turns};
        send_event(&evt);
    }
}

typedef struct {
    input_button_t button;
} emit_ctx_t;

static void emit(input_event_type_t type, void *ctx)
{
    input_event_t evt = {.button = ((emit_ctx_t *)ctx)->button, .type = type};
    send_event(&evt);
}

static void input_task(void *arg)
{
    bool was_paused = false;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last_wake, POLL_TICKS);
        if (s_paused) {
            was_paused = true;
            continue;
        }
        if (was_paused) {
            was_paused = false;
            start_buttons();
            last_wake = xTaskGetTickCount();
            continue;
        }
        uint32_t now = now_ms();
        static uint32_t ticks;
        bool second = ++ticks % (1000 / (POLL_TICKS * portTICK_PERIOD_MS)) == 0;
        for (int i = 0; i < INPUT_BTN_COUNT; i++) {
            if (s_disabled[i]) {
                continue;
            }
            if (has_external_pullup(i)) {
                // Sem o resistor de 10 kΩ, o pino fica solto e muda sozinho.
                int raw = gpio_get_level(s_pins[i]);
                if (raw != s_last_raw[i]) {
                    s_last_raw[i] = raw;
                    s_raw_changes[i]++;
                }
                if (second) {
                    if (s_raw_changes[i] >= NOISE_CHANGES) {
                        s_disabled[i] = true;
                        ESP_LOGW(TAG, "O botão %s (GPIO %d) muda sozinho: falta o resistor de 10 kΩ para o 3V3? "
                                      "Desligado até reiniciar.", input_button_name((input_button_t)i), s_pins[i]);
                        continue;
                    }
                    s_raw_changes[i] = 0;
                }
            }
            s_buttons[i].double_click = s_double_click[i];
            s_buttons[i].long_ms = s_long_ms[i];
            emit_ctx_t ctx = {.button = (input_button_t)i};
            button_update(&s_buttons[i], is_pressed(i), now, emit, &ctx);
        }
        poll_encoder();
    }
}

esp_err_t input_init(void)
{
    if (s_task != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    s_queue = xQueueCreate(QUEUE_LEN, sizeof(input_event_t));
    if (s_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        s_double_click[i] = false;  // o mapa de controles (RH-18) não usa duplo clique
        s_long_ms[i] = INPUT_LONG_PRESS_MS;
    }
    config_pins();  // o pull-up dos fios do giratório vem antes do contador
    esp_err_t err = init_encoder();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "O contador do giratório não iniciou: %s. Os botões funcionam sem ele.",
                 esp_err_to_name(err));
        s_pcnt = NULL;
    }
    start_buttons();
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        if (s_buttons[i].phase == BTN_BLOCKED) {
            ESP_LOGW(TAG, "O botão %s já está apertado ao ligar (GPIO %d). Ele só conta depois de solto.",
                     input_button_name((input_button_t)i), s_pins[i]);
        }
    }
    if (xTaskCreate(input_task, "input", TASK_STACK, NULL, TASK_PRIORITY, &s_task) != pdPASS) {
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Botões prontos.");
    return ESP_OK;
}

bool input_get_event(input_event_t *event, uint32_t timeout_ms)
{
    if (s_queue == NULL || event == NULL) {
        return false;
    }
    return xQueueReceive(s_queue, event, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void input_flush(void)
{
    if (s_queue != NULL) {
        xQueueReset(s_queue);
    }
}

void input_set_double_click(input_button_t button, bool enabled)
{
    if (button < INPUT_BTN_COUNT) {
        s_double_click[button] = enabled;
    }
}

void input_set_long_press_ms(input_button_t button, uint32_t ms)
{
    if (button < INPUT_BTN_COUNT && ms > 0) {
        s_long_ms[button] = ms;
    }
}

void input_pause(bool paused)
{
    if (s_task == NULL) {
        return;
    }
    s_paused = paused;
    // Espera a tarefa ver a mudança (ela acorda a cada 10 ms).
    vTaskDelay(pdMS_TO_TICKS(30));
    if (!paused) {
        input_flush();
    }
}

const char *input_button_name(input_button_t button)
{
    switch (button) {
    case INPUT_BTN_RIGHT:
        return "direita";
    case INPUT_BTN_LEFT:
        return "esquerda";
    case INPUT_BTN_UP:
        return "cima";
    case INPUT_BTN_DOWN:
        return "baixo";
    case INPUT_BTN_CLICK:
        return "clique do giratório";
    case INPUT_BTN_VOL_UP:
        return "volume +";
    case INPUT_BTN_VOL_DOWN:
        return "volume -";
    default:
        return "?";
    }
}

const char *input_event_name(input_event_type_t type)
{
    switch (type) {
    case INPUT_EVT_CLICK:
        return "clique";
    case INPUT_EVT_DOUBLE_CLICK:
        return "duplo clique";
    case INPUT_EVT_LONG_PRESS:
        return "segurou";
    case INPUT_EVT_TURN:
        return "girou";
    }
    return "?";
}
