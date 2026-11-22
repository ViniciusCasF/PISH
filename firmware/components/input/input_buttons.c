// Lógica de um botão: filtro de repique e eventos (Parte 3).

#include "input_buttons.h"

void button_init(button_state_t *b, bool pressed, uint32_t now_ms, bool double_click)
{
    b->double_click = double_click;
    b->long_ms = INPUT_LONG_PRESS_MS;
    b->raw = pressed;
    b->stable = pressed;
    b->raw_since_ms = now_ms;
    b->phase = pressed ? BTN_BLOCKED : BTN_IDLE;
    b->phase_since_ms = now_ms;
}

static void set_phase(button_state_t *b, button_phase_t phase, uint32_t now_ms)
{
    b->phase = phase;
    b->phase_since_ms = now_ms;
}

void button_update(button_state_t *b, bool pressed, uint32_t now_ms, button_emit_t emit, void *ctx)
{
    // Filtro de repique: a leitura só vale depois de ficar igual por um tempo.
    if (pressed != b->raw) {
        b->raw = pressed;
        b->raw_since_ms = now_ms;
    }
    bool changed = false;
    if (b->raw != b->stable && now_ms - b->raw_since_ms >= INPUT_DEBOUNCE_MS) {
        b->stable = b->raw;
        changed = true;
    }
    uint32_t elapsed = now_ms - b->phase_since_ms;

    switch (b->phase) {
    case BTN_IDLE:
        if (changed && b->stable) {
            set_phase(b, BTN_PRESSED, now_ms);
        }
        break;

    case BTN_PRESSED:
        if (changed && !b->stable) {
            if (b->double_click) {
                set_phase(b, BTN_WAIT_SECOND, now_ms);
            } else {
                emit(INPUT_EVT_CLICK, ctx);
                set_phase(b, BTN_IDLE, now_ms);
            }
        } else if (elapsed >= b->long_ms) {
            emit(INPUT_EVT_LONG_PRESS, ctx);
            set_phase(b, BTN_WAIT_RELEASE, now_ms);
        }
        break;

    case BTN_WAIT_SECOND:
        if (changed && b->stable) {
            // O segundo clique conta no aperto, para responder rápido.
            emit(INPUT_EVT_DOUBLE_CLICK, ctx);
            set_phase(b, BTN_WAIT_RELEASE, now_ms);
        } else if (elapsed >= INPUT_DOUBLE_CLICK_MS) {
            emit(INPUT_EVT_CLICK, ctx);
            set_phase(b, BTN_IDLE, now_ms);
        }
        break;

    case BTN_WAIT_RELEASE:
    case BTN_BLOCKED:
        if (changed && !b->stable) {
            set_phase(b, BTN_IDLE, now_ms);
        }
        break;
    }
}
