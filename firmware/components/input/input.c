// Botões da pulseira (Parte 3).
// Documentação oficial: docs/hardware/README.md, Parte 3 e tabela de pinos.
//
// Como funciona:
// - A tarefa "input" lê os cinco botões a cada 10 ms (o tick do FreeRTOS).
//   Ler de tempos em tempos já filtra o repique e não precisa de interrupção.
// - Cada botão passa pela lógica de input_buttons.c, que gera os eventos.
// - Os eventos vão para uma fila; quem usa os botões lê com input_get_event().

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "esp_log.h"

#include "input.h"
#include "input_buttons.h"

static const char *TAG = "input";

#define TASK_STACK     3072
#define TASK_PRIORITY  4      // abaixo do player e do Bluetooth
#define QUEUE_LEN      16
#define POLL_TICKS     1      // 10 ms com o tick padrão de 100 Hz

// Pinos da tabela de docs/hardware/README.md. Todos com pull-up interno: o
// botão liga o pino ao GND, então apertado = nível 0.
static const int s_pins[INPUT_BTN_COUNT] = {
    [INPUT_BTN_RIGHT] = 21,
    [INPUT_BTN_LEFT] = 22,
    [INPUT_BTN_UP] = 16,
    [INPUT_BTN_DOWN] = 17,
    [INPUT_BTN_CLICK] = 4,
};

static QueueHandle_t s_queue;
static TaskHandle_t s_task;
static button_state_t s_buttons[INPUT_BTN_COUNT];
static volatile bool s_double_click[INPUT_BTN_COUNT];
static volatile bool s_paused;
static volatile uint32_t s_dropped;

static uint32_t now_ms(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static void config_pins(void)
{
    uint64_t mask = 0;
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        mask |= 1ULL << s_pins[i];
    }
    gpio_config_t cfg = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
}

static bool is_pressed(int button)
{
    return gpio_get_level(s_pins[button]) == 0;
}

static void start_buttons(void)
{
    config_pins();
    vTaskDelay(1);  // o pull-up carrega o fio antes da primeira leitura
    uint32_t now = now_ms();
    for (int i = 0; i < INPUT_BTN_COUNT; i++) {
        button_init(&s_buttons[i], is_pressed(i), now, s_double_click[i]);
    }
}

typedef struct {
    input_button_t button;
} emit_ctx_t;

static void emit(input_event_type_t type, void *ctx)
{
    input_event_t evt = {.button = ((emit_ctx_t *)ctx)->button, .type = type};
    if (xQueueSend(s_queue, &evt, 0) != pdTRUE) {
        s_dropped++;  // ninguém está lendo os eventos
    }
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
        for (int i = 0; i < INPUT_BTN_COUNT; i++) {
            s_buttons[i].double_click = s_double_click[i];
            emit_ctx_t ctx = {.button = (input_button_t)i};
            button_update(&s_buttons[i], is_pressed(i), now, emit, &ctx);
        }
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
        s_double_click[i] = true;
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
    }
    return "?";
}
