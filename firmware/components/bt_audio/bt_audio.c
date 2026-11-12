// Conexão com o fone Bluetooth (Parte 1).
// Documentação oficial: docs/hardware/README.md, Parte 1.
//
// Como funciona:
// - A pilha Bluetooth chama gap_cb() e a2dp_cb() nas tarefas dela.
// - Os eventos de conexão e de áudio, os pedidos das funções públicas e o
//   relógio de 1 s vão para a fila da tarefa "bt_audio". Só essa tarefa muda
//   o estado da conexão, então ele nunca muda em duas tarefas ao mesmo tempo.
// - O relógio repete o que ficou sem resposta: reconexão a cada 10 s e os
//   comandos de início e fim do áudio.
// - a2dp_data_cb() entrega o áudio à pilha. Ela nunca entrega mais rápido que
//   o tempo real nem deixa a fila de envio tomar a memória toda.

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "freertos/timers.h"

#include "esp_a2dp_api.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"

#include "bt_audio.h"

static const char *TAG = "bt_audio";

#define DEVICE_NAME           "SoundWatch"
#define NVS_NAMESPACE         "bt_audio"
#define NVS_KEY_ADDR          "peer_addr"
#define NVS_KEY_NAME          "peer_name"

#define MAX_FOUND             20     // dispositivos guardados por busca
#define QUEUE_LEN             16
#define TASK_STACK            4096
#define TASK_PRIORITY         5
#define TICK_MS               1000   // período do relógio interno
#define RECONNECT_TICKS       10     // intervalo entre as tentativas de reconexão
#define FIRST_RECONNECT_TICKS 2      // primeira tentativa, logo depois de ligar
#define CONNECT_TIMEOUT_TICKS 20     // desiste de uma tentativa de conexão
#define MEDIA_TIMEOUT_TICKS   5      // repete um comando de áudio sem resposta
#define NAME_DISCOVERY_MS     30000  // tempo extra da busca para ler os nomes
#define SBC_MAX_BITPOOL       35     // qualidade média do SBC: ~229 kbps em 44,1 kHz estéreo
#define HEAP_RESERVE          (32 * 1024)  // memória que a fila do Bluetooth nunca pode tomar
#define STUCK_TICKS           3      // segundos com pouca memória antes de reiniciar o envio
#define PACKET_HEAP           4112   // memória que o ESP-IDF usa por pacote de áudio na fila
#define BYTES_PER_SEC         (BT_AUDIO_SAMPLE_RATE * 4)
// Áudio que a pilha pode pedir de uma vez, além do tempo real: 100 ms. Cobre
// os atrasos normais dela (até 61 ms por pedido) e limita a rajada depois de uma pausa.
#define BURST_BYTES           (BYTES_PER_SEC / 10)

// Pacotes ACL permitidos em cada modo do link (máscara do HCI). Os bits DMx/DHx
// liberam os pacotes de 1 Mbps; os bits NO_x_DHx proíbem os de 2 e 3 Mbps.
#define PKT_BASIC  (ESP_BT_ACL_PKT_TYPES_MASK_DM1 | ESP_BT_ACL_PKT_TYPES_MASK_DH1 |       \
                    ESP_BT_ACL_PKT_TYPES_MASK_DM3 | ESP_BT_ACL_PKT_TYPES_MASK_DH3 |       \
                    ESP_BT_ACL_PKT_TYPES_MASK_DM5 | ESP_BT_ACL_PKT_TYPES_MASK_DH5)
#define PKT_NO_3M  (ESP_BT_ACL_PKT_TYPES_MASK_NO_3_DH1 | ESP_BT_ACL_PKT_TYPES_MASK_NO_3_DH3 | \
                    ESP_BT_ACL_PKT_TYPES_MASK_NO_3_DH5)
#define PKT_NO_2M  (ESP_BT_ACL_PKT_TYPES_MASK_NO_2_DH1 | ESP_BT_ACL_PKT_TYPES_MASK_NO_2_DH3 | \
                    ESP_BT_ACL_PKT_TYPES_MASK_NO_2_DH5)

#define CHECK(call, what)                                                       \
    do {                                                                        \
        esp_err_t err_ = (call);                                                \
        if (err_ != ESP_OK) {                                                   \
            ESP_LOGE(TAG, "Falha ao %s: %s", what, esp_err_to_name(err_));      \
            return err_;                                                        \
        }                                                                       \
    } while (0)

typedef enum {
    MEDIA_IDLE,      // sem áudio
    MEDIA_CHECKING,  // perguntou se o canal de áudio está pronto
    MEDIA_STARTING,  // pediu para começar
    MEDIA_STARTED,   // enviando
    MEDIA_STOPPING,  // pediu para parar
} media_state_t;

typedef enum {
    MSG_A2DP,        // evento da pilha A2DP
    MSG_TICK,        // relógio interno
    MSG_CONNECT,     // bt_audio_connect()
    MSG_DISCONNECT,  // bt_audio_disconnect()
    MSG_FORGET,      // bt_audio_forget()
    MSG_MEDIA,       // bt_audio_start() ou bt_audio_stop()
} msg_type_t;

typedef struct {
    msg_type_t type;
    esp_a2d_cb_event_t event;
    union {
        esp_a2d_cb_param_t a2d;
        bt_audio_device_t dev;
    };
} msg_t;

static QueueHandle_t s_queue;
static TimerHandle_t s_timer;
static SemaphoreHandle_t s_lock;          // protege os dados lidos por outras tarefas
static SemaphoreHandle_t s_scan_done;     // a busca terminou
static SemaphoreHandle_t s_connect_done;  // a conexão pedida pelo usuário terminou
static SemaphoreHandle_t s_rssi_done;     // chegou a leitura do sinal
static volatile int8_t s_rssi_delta;

static volatile bt_audio_state_t s_state = BT_AUDIO_STATE_OFF;
static volatile bool s_scanning;
static volatile bool s_want_stream;
static volatile bool s_auto_reconnect;
static volatile bt_audio_source_t s_source;
static volatile bt_audio_link_mode_t s_link_mode = BT_AUDIO_LINK_2M;
static volatile bt_audio_power_t s_power = BT_AUDIO_POWER_MAX;
static volatile bool s_heap_low;          // envio pausado por falta de memória
static volatile uint32_t s_heap_pauses;   // vezes que o envio pausou por falta de memória
static volatile uint32_t s_limited;       // quadros negados pelo limite de tempo real
static volatile uint32_t s_sent_bytes;    // bytes entregues à pilha
static volatile uint32_t s_max_gap_ms;    // maior intervalo entre pedidos desde a última consulta
static volatile uint32_t s_min_free;      // menor memória livre desde a última consulta
static volatile uint32_t s_heap_base;     // memória livre com a fila vazia, no início do envio
static volatile bool s_stream_begin;      // o envio (re)começou: zera as medidas do callback
static volatile uint16_t s_pkt_types;     // pacotes aceitos pelo link
static volatile uint16_t s_audio_mtu;
// Só o callback de áudio mexe nestes.
static int64_t s_budget_time_us;          // até quando o saldo de bytes foi contado
static int32_t s_budget;                  // bytes que a pilha ainda pode pedir agora
static int64_t s_last_request_us;
static uint32_t s_stream_restarts;        // vezes que o envio foi reiniciado
static uint32_t s_low_ticks;              // segundos seguidos com pouca memória
static bool s_restarting;                 // suspensão pedida para reiniciar o envio

// Só a tarefa bt_audio mexe nestes.
static media_state_t s_media = MEDIA_IDLE;
static uint32_t s_state_ticks;
static uint32_t s_media_ticks;
static uint32_t s_since_attempt = RECONNECT_TICKS - FIRST_RECONNECT_TICKS;
static bool s_manual;                     // a tentativa atual foi pedida pelo usuário
static bool s_has_pending;
static bt_audio_device_t s_pending;       // conexão pedida enquanto outra estava em andamento
static esp_err_t s_connect_result;

// Escritos só pela tarefa bt_audio (e pela init), sempre com s_lock.
static bt_audio_device_t s_target;        // fone conectado ou em conexão
static bt_audio_device_t s_saved;         // fone salvo na NVS
static bool s_has_saved;

// Escritos pela tarefa do GAP durante a busca, com s_lock.
static bt_audio_device_t s_found[MAX_FOUND];
static size_t s_found_count;

static void lock(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void unlock(void)
{
    xSemaphoreGive(s_lock);
}

static const char *name_or_default(const char *name)
{
    return (name != NULL && name[0] != '\0') ? name : "(sem nome)";
}

static void set_state(bt_audio_state_t state)
{
    if (s_state != state) {
        s_state = state;
        s_state_ticks = 0;
    }
}

void bt_audio_addr_to_str(const uint8_t addr[6], char *str, size_t size)
{
    snprintf(str, size, "%02x:%02x:%02x:%02x:%02x:%02x",
             addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
}

bool bt_audio_str_to_addr(const char *str, uint8_t addr[6])
{
    unsigned int b[6];
    char extra;
    if (str == NULL ||
        sscanf(str, "%x:%x:%x:%x:%x:%x%c", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &extra) != 6) {
        return false;
    }
    for (int i = 0; i < 6; i++) {
        if (b[i] > 0xff) {
            return false;
        }
        addr[i] = (uint8_t)b[i];
    }
    return true;
}

// ---------------------------------------------------------------------------
// Fone salvo na NVS
// ---------------------------------------------------------------------------

static void load_saved(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return;  // nenhum fone salvo ainda
    }
    bt_audio_device_t dev = {.rssi = BT_AUDIO_RSSI_UNKNOWN, .is_audio = true};
    size_t len = sizeof(dev.addr);
    if (nvs_get_blob(h, NVS_KEY_ADDR, dev.addr, &len) == ESP_OK && len == sizeof(dev.addr)) {
        len = sizeof(dev.name);
        if (nvs_get_str(h, NVS_KEY_NAME, dev.name, &len) != ESP_OK) {
            dev.name[0] = '\0';
        }
        lock();
        s_saved = dev;
        s_has_saved = true;
        unlock();
    }
    nvs_close(h);
}

static void store_saved(const bt_audio_device_t *dev)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_blob(h, NVS_KEY_ADDR, dev->addr, sizeof(dev->addr));
        if (err == ESP_OK) {
            err = nvs_set_str(h, NVS_KEY_NAME, dev->name);
        }
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Não foi possível salvar o fone na memória: %s", esp_err_to_name(err));
    }
}

static void erase_saved(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
    }
}

// ---------------------------------------------------------------------------
// Busca (GAP)
// ---------------------------------------------------------------------------

static bool is_audio_cod(uint32_t cod)
{
    // Fones e caixas de som: classe principal "Áudio/Vídeo" ou serviço "Rendering".
    // Celulares também anunciam o serviço "Áudio", por isso ele não entra aqui.
    return esp_bt_gap_get_cod_major_dev(cod) == ESP_BT_COD_MAJOR_DEV_AV ||
           (esp_bt_gap_get_cod_srvc(cod) & ESP_BT_COD_SRVC_RENDERING) != 0;
}

static void copy_name(char *dst, const uint8_t *src, size_t len)
{
    if (len >= BT_AUDIO_NAME_MAX) {
        len = BT_AUDIO_NAME_MAX - 1;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void name_from_eir(uint8_t *eir, char *name)
{
    uint8_t len = 0;
    uint8_t *data = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
    if (data == NULL) {
        data = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &len);
    }
    if (data != NULL) {
        copy_name(name, data, len);
    }
}

// Junta os dados de um resultado da busca. O mesmo dispositivo pode aparecer
// mais de uma vez: primeiro com o sinal e a classe, depois com o nome.
static void found_update(const esp_bt_gap_cb_param_t *param)
{
    uint32_t cod = 0;
    bool has_cod = false;
    int8_t rssi = 0;
    bool has_rssi = false;
    char name[BT_AUDIO_NAME_MAX] = "";

    for (int i = 0; i < param->disc_res.num_prop; i++) {
        const esp_bt_gap_dev_prop_t *p = &param->disc_res.prop[i];
        switch (p->type) {
        case ESP_BT_GAP_DEV_PROP_COD:
            memcpy(&cod, p->val, sizeof(cod));
            has_cod = true;
            break;
        case ESP_BT_GAP_DEV_PROP_RSSI:
            rssi = *(const int8_t *)p->val;
            has_rssi = true;
            break;
        case ESP_BT_GAP_DEV_PROP_BDNAME:
            if (p->len > 0) {
                copy_name(name, p->val, (size_t)p->len);
            }
            break;
        case ESP_BT_GAP_DEV_PROP_EIR:
            if (name[0] == '\0') {
                name_from_eir(p->val, name);
            }
            break;
        default:
            break;
        }
    }

    lock();
    bt_audio_device_t *dev = NULL;
    for (size_t i = 0; i < s_found_count; i++) {
        if (memcmp(s_found[i].addr, param->disc_res.bda, 6) == 0) {
            dev = &s_found[i];
            break;
        }
    }
    if (dev == NULL && s_found_count < MAX_FOUND) {
        dev = &s_found[s_found_count++];
        memset(dev, 0, sizeof(*dev));
        memcpy(dev->addr, param->disc_res.bda, 6);
        dev->rssi = BT_AUDIO_RSSI_UNKNOWN;
    }
    if (dev != NULL) {
        if (has_cod) {
            dev->cod = cod;
            dev->is_audio = is_audio_cod(cod);
        }
        if (has_rssi) {
            dev->rssi = rssi;
        }
        if (name[0] != '\0') {
            strlcpy(dev->name, name, sizeof(dev->name));
        }
    }
    unlock();
}

static void gap_cb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_BT_GAP_DISC_RES_EVT:
        if (s_scanning) {
            found_update(param);
        }
        break;

    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        // "Parou" chega depois da busca e da leitura dos nomes.
        if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
            xSemaphoreGive(s_scan_done);
        }
        break;

    case ESP_BT_GAP_AUTH_CMPL_EVT:
        if (param->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) {
            ESP_LOGI(TAG, "Pareado com %s.", name_or_default((const char *)param->auth_cmpl.device_name));
        } else {
            ESP_LOGW(TAG, "O pareamento falhou (código %d). Se o fone já foi pareado antes, "
                          "rode bt_forget, coloque o fone no modo de pareamento e conecte de novo.",
                     param->auth_cmpl.stat);
        }
        break;

    case ESP_BT_GAP_PIN_REQ_EVT: {
        // Pareamento antigo, sem SSP: os fones usam a senha 0000.
        esp_bt_pin_code_t pin;
        uint8_t len = param->pin_req.min_16_digit ? 16 : 4;
        memset(pin, '0', sizeof(pin));
        ESP_LOGI(TAG, "O fone pediu uma senha. Respondendo com %d zeros.", (int)len);
        esp_bt_gap_pin_reply(param->pin_req.bda, true, len, pin);
        break;
    }

    case ESP_BT_GAP_CFM_REQ_EVT:
        // SSP: o fone não tem tela, então a confirmação é automática.
        esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, true);
        break;

    case ESP_BT_GAP_KEY_NOTIF_EVT:
        ESP_LOGI(TAG, "Senha do pareamento: %06" PRIu32, param->key_notif.passkey);
        break;

    case ESP_BT_GAP_READ_RSSI_DELTA_EVT:
        if (param->read_rssi_delta.stat == ESP_BT_STATUS_SUCCESS) {
            s_rssi_delta = param->read_rssi_delta.rssi_delta;
            xSemaphoreGive(s_rssi_done);
        }
        break;

    case ESP_BT_GAP_ACL_PKT_TYPE_CHANGED_EVT:
        if (param->set_acl_pkt_types.status == ESP_BT_STATUS_SUCCESS) {
            char names[96];
            s_pkt_types = param->set_acl_pkt_types.pkt_types;
            bt_audio_packet_types_str(s_pkt_types, names, sizeof(names));
            ESP_LOGI(TAG, "Link com o fone no modo %s. Pacotes aceitos: %s (0x%04x).",
                     bt_audio_link_mode_name(s_link_mode), names, (unsigned)s_pkt_types);
        } else {
            ESP_LOGW(TAG, "O modo do link não mudou (código %d).", param->set_acl_pkt_types.status);
        }
        break;

    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// Conexão e áudio (A2DP), na tarefa bt_audio
// ---------------------------------------------------------------------------

static void post(const msg_t *msg, TickType_t wait)
{
    if (xQueueSend(s_queue, msg, wait) != pdTRUE && msg->type != MSG_TICK) {
        ESP_LOGW(TAG, "Fila de eventos cheia: um evento foi perdido.");
    }
}

static void a2dp_cb(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *param)
{
    msg_t msg = {.type = MSG_A2DP, .event = event};
    if (param != NULL) {
        memcpy(&msg.a2d, param, sizeof(msg.a2d));
    }
    post(&msg, pdMS_TO_TICKS(100));
}

// Pedida pela pilha sempre que precisa de mais áudio para enviar.
static size_t free_heap(void)
{
    return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

// Depois de qualquer pausa, o ESP-IDF pede o áudio atrasado em dobro (até 21
// quadros a cada 30 ms, contra 10 do tempo real). O fone não precisa desse
// áudio velho, e a rajada congestiona o link de novo. O saldo abaixo cresce no
// ritmo do tempo real, com no máximo BURST_BYTES guardados.
static bool budget_take(int64_t now_us, int32_t len)
{
    int64_t add = (now_us - s_budget_time_us) * 441 / 2500;  // 176400 bytes por segundo
    if (add >= BURST_BYTES) {
        s_budget = BURST_BYTES;
        s_budget_time_us = now_us;
    } else if (add > 0) {
        s_budget += (int32_t)add;
        if (s_budget > BURST_BYTES) {
            s_budget = BURST_BYTES;
        }
        s_budget_time_us += add * 2500 / 441;
    }
    if (s_budget < len) {
        return false;
    }
    s_budget -= len;
    return true;
}

static int32_t a2dp_data_cb(uint8_t *buf, int32_t len)
{
    if (buf == NULL || len <= 0) {
        return 0;  // len = -1: pedido para descartar o buffer
    }
    int64_t now_us = esp_timer_get_time();
    if (s_stream_begin) {
        s_stream_begin = false;
        s_budget = BURST_BYTES;
        s_budget_time_us = now_us;
        s_last_request_us = now_us;
    }
    uint32_t gap_ms = (uint32_t)((now_us - s_last_request_us) / 1000);
    s_last_request_us = now_us;
    if (gap_ms > s_max_gap_ms) {
        s_max_gap_ms = gap_ms;
    }
    size_t free_now = free_heap();
    if (free_now < s_min_free) {
        s_min_free = (uint32_t)free_now;
    }

    // Com o sinal fraco, a fila de envio do ESP-IDF cresce e pode tomar toda a
    // memória; aí a pilha Bluetooth trava e não se recupera nem com o sinal de
    // volta. Abaixo da reserva, não entrega áudio novo: o ESP-IDF não cria
    // pacotes até a fila esvaziar, e a música espera no buffer do player.
    if (free_now < HEAP_RESERVE) {
        if (!s_heap_low) {
            s_heap_low = true;
            s_heap_pauses++;
        }
        return 0;
    }
    s_heap_low = false;
    if (!budget_take(now_us, len)) {
        s_limited++;
        return 0;
    }

    int32_t filled = 0;
    bt_audio_source_t source = s_source;
    if (source != NULL && s_want_stream) {
        filled = source(buf, len);
        if (filled < 0) {
            filled = 0;
        } else if (filled > len) {
            filled = len;
        }
    }
    if (filled < len) {
        memset(buf + filled, 0, (size_t)(len - filled));  // silêncio no que faltou
    }
    s_sent_bytes += (uint32_t)len;
    return len;
}

static void tick_cb(TimerHandle_t timer)
{
    msg_t msg = {.type = MSG_TICK};
    post(&msg, 0);  // a tarefa do relógio não pode esperar
}

static void finish_manual(esp_err_t result)
{
    if (s_manual) {
        s_manual = false;
        s_connect_result = result;
        xSemaphoreGive(s_connect_done);
    }
}

static uint16_t link_mode_mask(bt_audio_link_mode_t mode)
{
    switch (mode) {
    case BT_AUDIO_LINK_3M:
        return ESP_BT_ACL_PKT_TYPES_MASK_DM1 | PKT_NO_2M;  // o DM1 é obrigatório
    case BT_AUDIO_LINK_1M:
        return PKT_BASIC | PKT_NO_2M | PKT_NO_3M;
    case BT_AUDIO_LINK_2M:
        return PKT_BASIC | PKT_NO_3M;
    default:
        return PKT_BASIC;
    }
}

static esp_err_t apply_power(bt_audio_power_t power)
{
    switch (power) {
    case BT_AUDIO_POWER_AUTO:
        return esp_bredr_tx_power_set(ESP_PWR_LVL_P3, ESP_PWR_LVL_P9);
    case BT_AUDIO_POWER_LOW:
        return esp_bredr_tx_power_set(ESP_PWR_LVL_N0, ESP_PWR_LVL_N0);
    default:
        return esp_bredr_tx_power_set(ESP_PWR_LVL_P9, ESP_PWR_LVL_P9);
    }
}

// Aplica o modo do link (tipos de pacote) à conexão com o fone.
static void apply_link_mode(const uint8_t addr[6])
{
    uint8_t bda[6];
    memcpy(bda, addr, sizeof(bda));
    esp_err_t err = esp_bt_gap_set_acl_pkt_types(bda, link_mode_mask(s_link_mode));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Não foi possível mudar o modo do link: %s", esp_err_to_name(err));
    }
}

static void start_connect(const bt_audio_device_t *dev, bool manual)
{
    char addr[18];
    uint8_t bda[6];
    bt_audio_addr_to_str(dev->addr, addr, sizeof(addr));
    memcpy(bda, dev->addr, sizeof(bda));

    lock();
    s_target = *dev;
    unlock();
    s_manual = manual;
    s_since_attempt = 0;

    ESP_LOGI(TAG, "Conectando a %s (%s)...", name_or_default(dev->name), addr);
    esp_err_t err = esp_a2d_source_connect(bda);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Não foi possível iniciar a conexão: %s", esp_err_to_name(err));
        finish_manual(err);
        return;
    }
    set_state(BT_AUDIO_STATE_CONNECTING);
}

static void start_pending(void)
{
    if (s_has_pending) {
        s_has_pending = false;
        start_connect(&s_pending, true);
    }
}

static void disconnect_target(void)
{
    uint8_t bda[6];
    memcpy(bda, s_target.addr, sizeof(bda));
    esp_err_t err = esp_a2d_source_disconnect(bda);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Não foi possível desconectar: %s", esp_err_to_name(err));
    }
}

static void media_update(void)
{
    if (s_state != BT_AUDIO_STATE_CONNECTED && s_state != BT_AUDIO_STATE_STREAMING) {
        return;
    }
    if (s_want_stream && s_media == MEDIA_IDLE) {
        if (esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY) == ESP_OK) {
            s_media = MEDIA_CHECKING;
            s_media_ticks = 0;
        }
    } else if (!s_want_stream && s_media == MEDIA_STARTED) {
        if (esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND) == ESP_OK) {
            s_media = MEDIA_STOPPING;
            s_media_ticks = 0;
        }
    }
}

static void on_connection_state(const esp_a2d_cb_param_t *p)
{
    char addr[18];
    bt_audio_addr_to_str(p->conn_stat.remote_bda, addr, sizeof(addr));

    switch (p->conn_stat.state) {
    case ESP_A2D_CONNECTION_STATE_CONNECTED: {
        lock();
        if (memcmp(s_target.addr, p->conn_stat.remote_bda, 6) != 0) {
            memset(&s_target, 0, sizeof(s_target));
            memcpy(s_target.addr, p->conn_stat.remote_bda, 6);
            s_target.rssi = BT_AUDIO_RSSI_UNKNOWN;
            s_target.is_audio = true;
        }
        bt_audio_device_t dev = s_target;
        bool changed = !s_has_saved || memcmp(s_saved.addr, dev.addr, 6) != 0 ||
                       strcmp(s_saved.name, dev.name) != 0;
        if (changed) {
            s_saved = dev;
            s_has_saved = true;
        }
        unlock();

        s_media = MEDIA_IDLE;
        s_auto_reconnect = true;
        s_audio_mtu = p->conn_stat.audio_mtu;
        s_pkt_types = 0;
        set_state(BT_AUDIO_STATE_CONNECTED);
        ESP_LOGI(TAG, "Conectado a %s (%s).", name_or_default(dev.name), addr);
        apply_link_mode(dev.addr);
        if (changed) {
            store_saved(&dev);
            ESP_LOGI(TAG, "Fone salvo. A pulseira reconecta a ele sozinha.");
        }

        if (s_has_pending) {
            if (memcmp(s_pending.addr, dev.addr, 6) == 0) {
                s_has_pending = false;  // conectou justamente ao fone pedido
                s_manual = true;
            } else {
                disconnect_target();    // o fone pedido conecta depois da desconexão
            }
        }
        finish_manual(ESP_OK);
        break;
    }

    case ESP_A2D_CONNECTION_STATE_DISCONNECTED: {
        bt_audio_state_t prev = s_state;
        s_media = MEDIA_IDLE;
        s_since_attempt = 0;
        s_audio_mtu = 0;
        s_pkt_types = 0;
        set_state(BT_AUDIO_STATE_DISCONNECTED);

        if (prev == BT_AUDIO_STATE_CONNECTING) {
            ESP_LOGW(TAG, "Não conectou a %s. Confira se o fone está ligado, perto e livre "
                          "(desconectado do celular).", addr);
            finish_manual(ESP_FAIL);
        } else if (prev == BT_AUDIO_STATE_CONNECTED || prev == BT_AUDIO_STATE_STREAMING) {
            if (p->conn_stat.disc_rsn == ESP_A2D_DISC_RSN_ABNORMAL) {
                ESP_LOGW(TAG, "A conexão com %s caiu (sinal perdido).", addr);
            } else {
                ESP_LOGI(TAG, "Desconectado de %s.", addr);
            }
            if (s_auto_reconnect && s_has_saved && !s_has_pending) {
                ESP_LOGI(TAG, "Tentando reconectar a cada %d s.", RECONNECT_TICKS);
            }
        }
        start_pending();
        break;
    }

    default:
        break;  // "conectando" e "desconectando" não mudam nada aqui
    }
}

static void on_audio_state(const esp_a2d_cb_param_t *p)
{
    if (p->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED) {
        s_media = MEDIA_STARTED;
        if (s_state == BT_AUDIO_STATE_CONNECTED) {
            set_state(BT_AUDIO_STATE_STREAMING);
        }
    } else {
        // O envio parou, a nosso pedido ou do fone. Se o áudio ainda estiver
        // ligado, o relógio pede para começar de novo.
        if (s_media != MEDIA_STOPPING) {
            ESP_LOGI(TAG, "O fone suspendeu o áudio.");
        }
        s_media = MEDIA_IDLE;
        if (s_state == BT_AUDIO_STATE_STREAMING) {
            set_state(BT_AUDIO_STATE_CONNECTED);
        }
    }
}

static void on_media_ack(const esp_a2d_cb_param_t *p)
{
    bool ok = p->media_ctrl_stat.status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS;

    switch (p->media_ctrl_stat.cmd) {
    case ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY:
        if (s_media != MEDIA_CHECKING) {
            break;
        }
        if (ok && s_want_stream && esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START) == ESP_OK) {
            // A fila de envio está vazia: a memória livre de agora é a
            // referência para estimar o tamanho da fila.
            s_heap_base = (uint32_t)free_heap();
            s_min_free = s_heap_base;
            s_stream_begin = true;
            s_media = MEDIA_STARTING;
            s_media_ticks = 0;
        } else {
            s_media = MEDIA_IDLE;  // tenta de novo no próximo segundo
        }
        break;

    case ESP_A2D_MEDIA_CTRL_START:
        if (ok) {
            s_media = MEDIA_STARTED;
            if (s_state == BT_AUDIO_STATE_CONNECTED) {
                set_state(BT_AUDIO_STATE_STREAMING);
            }
            ESP_LOGI(TAG, "Enviando áudio para o fone.");
        } else if (s_media == MEDIA_STARTING) {
            ESP_LOGW(TAG, "O fone recusou o início do áudio. Tentando de novo.");
            s_media = MEDIA_IDLE;
        }
        break;

    case ESP_A2D_MEDIA_CTRL_SUSPEND:
        if (ok) {
            s_media = MEDIA_IDLE;
            if (s_state == BT_AUDIO_STATE_STREAMING) {
                set_state(BT_AUDIO_STATE_CONNECTED);
            }
            if (s_restarting) {
                s_restarting = false;  // o envio volta no próximo segundo, com a fila vazia
            } else {
                ESP_LOGI(TAG, "Áudio parado.");
            }
        } else if (s_media == MEDIA_STOPPING) {
            s_media = MEDIA_STARTED;  // tenta parar de novo no próximo segundo
        }
        break;

    default:
        break;
    }
}

// Propõe ao fone a qualidade média do SBC (bitpool até 35) em vez da máxima
// (53). Com a máxima, fones como o Baseus Bowie MA10 congestionam o link, e a
// fila de envio do ESP-IDF cresce até ~110 KB e esgota a memória.
static void set_preferred_codec(const esp_a2d_cb_param_t *p)
{
    const esp_a2d_mcc_t *caps = &p->a2d_report_snk_codec_caps_stat.mcc;
    if (caps->type != ESP_A2D_MCT_SBC) {
        return;
    }
    esp_a2d_cie_sbc_t c = caps->cie.sbc_info;
    if (!(c.samp_freq & ESP_A2D_SBC_CIE_SF_44K) || !(c.ch_mode & ESP_A2D_SBC_CIE_CH_MODE_JOINT_STEREO) ||
        !(c.block_len & ESP_A2D_SBC_CIE_BLOCK_LEN_16) || !(c.num_subbands & ESP_A2D_SBC_CIE_NUM_SUBBANDS_8) ||
        !(c.alloc_mthd & ESP_A2D_SBC_CIE_ALLOC_MTHD_LOUDNESS)) {
        ESP_LOGW(TAG, "O fone não aceita a configuração proposta do SBC; fica a padrão.");
        return;
    }
    uint8_t min_bitpool = c.min_bitpool < 2 ? 2 : c.min_bitpool;
    uint8_t max_bitpool = c.max_bitpool < SBC_MAX_BITPOOL ? c.max_bitpool : SBC_MAX_BITPOOL;
    if (max_bitpool < min_bitpool) {
        return;
    }

    esp_a2d_mcc_t pref;
    memset(&pref, 0, sizeof(pref));
    pref.type = ESP_A2D_MCT_SBC;
    pref.cie.sbc_info.samp_freq = ESP_A2D_SBC_CIE_SF_44K;
    pref.cie.sbc_info.ch_mode = ESP_A2D_SBC_CIE_CH_MODE_JOINT_STEREO;
    pref.cie.sbc_info.block_len = ESP_A2D_SBC_CIE_BLOCK_LEN_16;
    pref.cie.sbc_info.num_subbands = ESP_A2D_SBC_CIE_NUM_SUBBANDS_8;
    pref.cie.sbc_info.alloc_mthd = ESP_A2D_SBC_CIE_ALLOC_MTHD_LOUDNESS;
    pref.cie.sbc_info.min_bitpool = min_bitpool;
    pref.cie.sbc_info.max_bitpool = max_bitpool;

    esp_err_t err = esp_a2d_source_set_pref_mcc(p->a2d_report_snk_codec_caps_stat.conn_hdl, &pref);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Não foi possível propor a qualidade do áudio: %s", esp_err_to_name(err));
        return;
    }
    ESP_LOGI(TAG, "Áudio: SBC 44,1 kHz estéreo, bitpool até %u (o fone aceita até %u).",
             (unsigned)max_bitpool, (unsigned)c.max_bitpool);
}

static void on_a2dp_event(esp_a2d_cb_event_t event, const esp_a2d_cb_param_t *p)
{
    switch (event) {
    case ESP_A2D_CONNECTION_STATE_EVT:
        on_connection_state(p);
        break;
    case ESP_A2D_AUDIO_STATE_EVT:
        on_audio_state(p);
        break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
        on_media_ack(p);
        break;
    case ESP_A2D_REPORT_SNK_CODEC_CAPS_EVT:
        set_preferred_codec(p);
        break;
    case ESP_A2D_SRC_SET_PREF_MCC_EVT:
        if (p->a2d_set_pref_mcc_stat.set_status != ESP_BT_STATUS_SUCCESS) {
            ESP_LOGW(TAG, "O fone recusou a qualidade proposta (código %d); fica a padrão.",
                     p->a2d_set_pref_mcc_stat.set_status);
        }
        break;
    default:
        ESP_LOGD(TAG, "Evento A2DP %d", event);
        break;
    }
}

static void on_tick(void)
{
    s_state_ticks++;

    switch (s_state) {
    case BT_AUDIO_STATE_DISCONNECTED:
        s_since_attempt++;
        if (s_has_pending) {
            start_pending();
        } else if (s_auto_reconnect && s_has_saved && !s_scanning &&
                   s_since_attempt >= RECONNECT_TICKS) {
            start_connect(&s_saved, false);
        }
        break;

    case BT_AUDIO_STATE_CONNECTING:
        if (s_state_ticks >= CONNECT_TIMEOUT_TICKS) {
            ESP_LOGW(TAG, "A conexão demorou demais. Tentativa cancelada.");
            s_since_attempt = 0;
            set_state(BT_AUDIO_STATE_DISCONNECTED);
            finish_manual(ESP_ERR_TIMEOUT);
        }
        break;

    case BT_AUDIO_STATE_CONNECTED:
    case BT_AUDIO_STATE_STREAMING:
        if (s_media == MEDIA_CHECKING || s_media == MEDIA_STARTING || s_media == MEDIA_STOPPING) {
            if (++s_media_ticks >= MEDIA_TIMEOUT_TICKS) {
                s_media = (s_media == MEDIA_STOPPING) ? MEDIA_STARTED : MEDIA_IDLE;
                s_restarting = false;
            }
        }
        // Rede de segurança: se a fila não esvazia por alguns segundos, suspende
        // e retoma o envio. A suspensão esvazia a fila do ESP-IDF e libera a memória.
        if (s_media == MEDIA_STARTED && s_want_stream && free_heap() < HEAP_RESERVE) {
            if (++s_low_ticks >= STUCK_TICKS &&
                esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND) == ESP_OK) {
                ESP_LOGW(TAG, "A fila do Bluetooth não esvazia (sinal fraco). Reiniciando o envio do áudio.");
                s_media = MEDIA_STOPPING;
                s_media_ticks = 0;
                s_restarting = true;
                s_stream_restarts++;
                s_low_ticks = 0;
            }
        } else {
            s_low_ticks = 0;
        }
        media_update();
        break;

    default:
        break;
    }
}

static void on_connect_request(const bt_audio_device_t *dev)
{
    s_auto_reconnect = true;  // volta a valer depois de um bt_audio_disconnect()

    switch (s_state) {
    case BT_AUDIO_STATE_DISCONNECTED:
        start_connect(dev, true);
        break;

    case BT_AUDIO_STATE_CONNECTING:
        // Espera a tentativa atual terminar.
        s_pending = *dev;
        s_has_pending = true;
        break;

    case BT_AUDIO_STATE_CONNECTED:
    case BT_AUDIO_STATE_STREAMING:
        if (memcmp(s_target.addr, dev->addr, 6) == 0) {
            s_manual = true;
            finish_manual(ESP_OK);  // já está conectado a esse fone
            break;
        }
        ESP_LOGI(TAG, "Desconectando do fone atual...");
        s_pending = *dev;
        s_has_pending = true;
        disconnect_target();
        break;

    default:
        s_manual = true;
        finish_manual(ESP_ERR_INVALID_STATE);
        break;
    }
}

static void on_disconnect_request(void)
{
    s_auto_reconnect = false;
    s_has_pending = false;
    s_want_stream = false;
    if (s_state == BT_AUDIO_STATE_CONNECTING || s_state == BT_AUDIO_STATE_CONNECTED ||
        s_state == BT_AUDIO_STATE_STREAMING) {
        disconnect_target();
    }
}

static void on_forget_request(void)
{
    lock();
    bt_audio_device_t old = s_saved;
    bool had = s_has_saved;
    memset(&s_saved, 0, sizeof(s_saved));
    s_has_saved = false;
    unlock();

    on_disconnect_request();
    erase_saved();
    if (had) {
        esp_bt_gap_remove_bond_device(old.addr);  // apaga as chaves do pareamento
        ESP_LOGI(TAG, "Fone %s esquecido.", name_or_default(old.name));
    }
}

static void handle_msg(const msg_t *msg)
{
    switch (msg->type) {
    case MSG_A2DP:
        on_a2dp_event(msg->event, &msg->a2d);
        break;
    case MSG_TICK:
        on_tick();
        break;
    case MSG_CONNECT:
        on_connect_request(&msg->dev);
        break;
    case MSG_DISCONNECT:
        on_disconnect_request();
        break;
    case MSG_FORGET:
        on_forget_request();
        break;
    case MSG_MEDIA:
        media_update();
        break;
    }
}

static void bt_audio_task(void *arg)
{
    msg_t msg;
    for (;;) {
        if (xQueueReceive(s_queue, &msg, portMAX_DELAY) == pdTRUE) {
            handle_msg(&msg);
        }
    }
}

// ---------------------------------------------------------------------------
// Funções públicas
// ---------------------------------------------------------------------------

esp_err_t bt_audio_init(void)
{
    if (s_state != BT_AUDIO_STATE_OFF || s_queue != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    s_lock = xSemaphoreCreateMutex();
    s_scan_done = xSemaphoreCreateBinary();
    s_connect_done = xSemaphoreCreateBinary();
    s_rssi_done = xSemaphoreCreateBinary();
    s_queue = xQueueCreate(QUEUE_LEN, sizeof(msg_t));
    if (s_lock == NULL || s_scan_done == NULL || s_connect_done == NULL || s_rssi_done == NULL ||
        s_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }

    load_saved();
    s_auto_reconnect = s_has_saved;
    s_min_free = (uint32_t)free_heap();

    // Só o Bluetooth Clássico: a memória do BLE volta para o sistema.
    CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE), "liberar a memória do BLE");
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    CHECK(esp_bt_controller_init(&bt_cfg), "iniciar o controlador Bluetooth");
    CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT), "ligar o controlador Bluetooth");
    // Potência de transmissão fixa em +9 dBm, o máximo do ESP32 (o padrão é de
    // 0 a +3 dBm): mais alcance até o fone. Precisa vir antes de qualquer transmissão.
    CHECK(apply_power(s_power), "definir a potência do Bluetooth");

    esp_bluedroid_config_t bd_cfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();  // SSP ligado
    CHECK(esp_bluedroid_init_with_cfg(&bd_cfg), "iniciar a pilha Bluedroid");
    CHECK(esp_bluedroid_enable(), "ligar a pilha Bluedroid");

    // Fones não têm tela nem teclado: pareamento SSP sem confirmação ("Just Works").
    esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_NONE;
    CHECK(esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &iocap, sizeof(iocap)),
          "configurar o pareamento");
    // Pareamento antigo: a senha é respondida em ESP_BT_GAP_PIN_REQ_EVT.
    esp_bt_pin_code_t pin = {0};
    CHECK(esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_VARIABLE, 0, pin), "configurar a senha");

    CHECK(esp_bt_gap_register_callback(gap_cb), "registrar o callback do GAP");
    CHECK(esp_bt_gap_set_device_name(DEVICE_NAME), "definir o nome Bluetooth");

    CHECK(esp_a2d_register_callback(a2dp_cb), "registrar o callback do A2DP");
    CHECK(esp_a2d_source_init(), "iniciar o A2DP");
    CHECK(esp_a2d_source_register_data_callback(a2dp_data_cb), "registrar a fonte de áudio");

    // A pulseira só conecta quando ela mesma pede: não aparece na busca de
    // outros aparelhos nem aceita conexões de fora.
    CHECK(esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE),
          "definir a visibilidade");

    s_state = BT_AUDIO_STATE_DISCONNECTED;
    if (xTaskCreate(bt_audio_task, "bt_audio", TASK_STACK, NULL, TASK_PRIORITY, NULL) != pdPASS) {
        s_state = BT_AUDIO_STATE_OFF;
        return ESP_ERR_NO_MEM;
    }
    s_timer = xTimerCreate("bt_audio", pdMS_TO_TICKS(TICK_MS), pdTRUE, NULL, tick_cb);
    if (s_timer == NULL || xTimerStart(s_timer, 0) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    // Os avisos do ESP-IDF sobre falta de áudio ("UNDERFLOW") aparecem a cada
    // 10 ms enquanto a reserva de memória segura o envio. Ficam só os erros.
    esp_log_level_set("BT_APPL", ESP_LOG_ERROR);

    ESP_LOGI(TAG, "Bluetooth ligado com o nome \"%s\".", DEVICE_NAME);
    if (s_has_saved) {
        char addr[18];
        bt_audio_addr_to_str(s_saved.addr, addr, sizeof(addr));
        ESP_LOGI(TAG, "Fone salvo: %s (%s). Reconectando...", name_or_default(s_saved.name), addr);
    }
    return ESP_OK;
}

esp_err_t bt_audio_scan(uint32_t seconds, bool only_audio,
                        bt_audio_device_t *out, size_t max, size_t *count)
{
    if (count != NULL) {
        *count = 0;
    }
    if (s_state == BT_AUDIO_STATE_OFF || s_scanning) {
        return ESP_ERR_INVALID_STATE;
    }
    if (out == NULL && max > 0) {
        return ESP_ERR_INVALID_ARG;
    }

    // A busca e a conexão disputam o rádio: suspende a reconexão automática
    // e espera uma tentativa em andamento terminar.
    s_scanning = true;
    for (int i = 0; i < 100 && s_state == BT_AUDIO_STATE_CONNECTING; i++) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    lock();
    s_found_count = 0;
    unlock();
    xSemaphoreTake(s_scan_done, 0);

    uint32_t units = (seconds * 100 + 127) / 128;  // unidades de 1,28 s
    if (units < 1) {
        units = 1;
    } else if (units > 0x30) {
        units = 0x30;
    }
    esp_err_t err = esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, (uint8_t)units, 0);
    if (err == ESP_OK) {
        TickType_t wait = pdMS_TO_TICKS(units * 1280 + NAME_DISCOVERY_MS);
        if (xSemaphoreTake(s_scan_done, wait) != pdTRUE) {
            esp_bt_gap_cancel_discovery();
            xSemaphoreTake(s_scan_done, pdMS_TO_TICKS(2000));
        }
    } else {
        ESP_LOGE(TAG, "Não foi possível começar a busca: %s", esp_err_to_name(err));
    }

    size_t n = 0;
    lock();
    for (size_t i = 0; i < s_found_count && n < max; i++) {
        if (!only_audio || s_found[i].is_audio) {
            out[n++] = s_found[i];
        }
    }
    unlock();
    s_scanning = false;

    // Do sinal mais forte para o mais fraco.
    for (size_t i = 1; i < n; i++) {
        bt_audio_device_t tmp = out[i];
        size_t j = i;
        while (j > 0 && out[j - 1].rssi < tmp.rssi) {
            out[j] = out[j - 1];
            j--;
        }
        out[j] = tmp;
    }

    if (count != NULL) {
        *count = n;
    }
    return err;
}

// Completa o nome a partir da última busca ou do fone salvo.
static void find_known_name(const uint8_t addr[6], char *name, size_t size)
{
    lock();
    if (s_has_saved && memcmp(s_saved.addr, addr, 6) == 0) {
        strlcpy(name, s_saved.name, size);
    }
    for (size_t i = 0; i < s_found_count; i++) {
        if (memcmp(s_found[i].addr, addr, 6) == 0 && s_found[i].name[0] != '\0') {
            strlcpy(name, s_found[i].name, size);
            break;
        }
    }
    unlock();
}

esp_err_t bt_audio_connect(const uint8_t addr[6], const char *name, uint32_t timeout_ms)
{
    if (addr == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_state == BT_AUDIO_STATE_OFF || s_scanning) {
        return ESP_ERR_INVALID_STATE;
    }

    msg_t msg = {.type = MSG_CONNECT};
    memcpy(msg.dev.addr, addr, 6);
    msg.dev.rssi = BT_AUDIO_RSSI_UNKNOWN;
    msg.dev.is_audio = true;
    if (name != NULL && name[0] != '\0') {
        strlcpy(msg.dev.name, name, sizeof(msg.dev.name));
    } else {
        find_known_name(addr, msg.dev.name, sizeof(msg.dev.name));
    }

    xSemaphoreTake(s_connect_done, 0);
    if (xQueueSend(s_queue, &msg, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    if (timeout_ms == 0) {
        return ESP_OK;
    }
    if (xSemaphoreTake(s_connect_done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    return s_connect_result;
}

static esp_err_t send_request(msg_type_t type)
{
    if (s_state == BT_AUDIO_STATE_OFF) {
        return ESP_ERR_INVALID_STATE;
    }
    msg_t msg = {.type = type};
    return xQueueSend(s_queue, &msg, pdMS_TO_TICKS(1000)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t bt_audio_disconnect(void)
{
    return send_request(MSG_DISCONNECT);
}

esp_err_t bt_audio_forget(void)
{
    return send_request(MSG_FORGET);
}

void bt_audio_set_source(bt_audio_source_t source)
{
    s_source = source;
}

bt_audio_source_t bt_audio_get_source(void)
{
    return s_source;
}

esp_err_t bt_audio_start(void)
{
    if (s_state == BT_AUDIO_STATE_OFF) {
        return ESP_ERR_INVALID_STATE;
    }
    s_want_stream = true;
    return send_request(MSG_MEDIA);
}

esp_err_t bt_audio_stop(void)
{
    if (s_state == BT_AUDIO_STATE_OFF) {
        return ESP_ERR_INVALID_STATE;
    }
    s_want_stream = false;  // o fone já passa a receber silêncio
    return send_request(MSG_MEDIA);
}

bt_audio_state_t bt_audio_get_state(void)
{
    return s_state;
}

const char *bt_audio_state_name(bt_audio_state_t state)
{
    switch (state) {
    case BT_AUDIO_STATE_OFF:
        return "desligado";
    case BT_AUDIO_STATE_DISCONNECTED:
        return "desconectado";
    case BT_AUDIO_STATE_CONNECTING:
        return "conectando";
    case BT_AUDIO_STATE_CONNECTED:
        return "conectado";
    case BT_AUDIO_STATE_STREAMING:
        return "enviando áudio";
    }
    return "?";
}

bool bt_audio_is_scanning(void)
{
    return s_scanning;
}

bool bt_audio_is_auto_reconnect(void)
{
    return s_auto_reconnect;
}

esp_err_t bt_audio_set_link_mode(bt_audio_link_mode_t mode)
{
    if (mode != BT_AUDIO_LINK_AUTO && mode != BT_AUDIO_LINK_3M && mode != BT_AUDIO_LINK_2M &&
        mode != BT_AUDIO_LINK_1M) {
        return ESP_ERR_INVALID_ARG;
    }
    s_link_mode = mode;
    bt_audio_device_t dev;
    if (bt_audio_get_connected(&dev)) {
        apply_link_mode(dev.addr);
    }
    return ESP_OK;
}

esp_err_t bt_audio_read_signal(int8_t *delta_db)
{
    bt_audio_device_t dev;
    if (delta_db == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!bt_audio_get_connected(&dev)) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_rssi_done, 0);
    esp_err_t err = esp_bt_gap_read_rssi_delta(dev.addr);
    if (err != ESP_OK) {
        return err;
    }
    if (xSemaphoreTake(s_rssi_done, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    *delta_db = s_rssi_delta;
    return ESP_OK;
}

esp_err_t bt_audio_set_power(bt_audio_power_t power)
{
    if (power != BT_AUDIO_POWER_MAX && power != BT_AUDIO_POWER_AUTO && power != BT_AUDIO_POWER_LOW) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_state == BT_AUDIO_STATE_OFF) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = apply_power(power);
    if (err == ESP_OK) {
        s_power = power;
    }
    return err;
}

bt_audio_power_t bt_audio_get_power(void)
{
    return s_power;
}

const char *bt_audio_power_name(bt_audio_power_t power)
{
    switch (power) {
    case BT_AUDIO_POWER_MAX:
        return "max (fixa em +9 dBm)";
    case BT_AUDIO_POWER_AUTO:
        return "auto (de +3 a +9 dBm, o fone regula)";
    case BT_AUDIO_POWER_LOW:
        return "baixa (fixa em 0 dBm, só para teste de perto)";
    }
    return "?";
}

// Pacotes de áudio parados na fila do ESP-IDF, estimados pela memória que
// sumiu desde o início do envio (cada pacote ocupa PACKET_HEAP bytes).
static uint32_t queue_estimate(uint32_t free_bytes)
{
    uint32_t base = s_heap_base;
    if (s_state != BT_AUDIO_STATE_STREAMING || base <= free_bytes) {
        return 0;
    }
    return (base - free_bytes + PACKET_HEAP / 2) / PACKET_HEAP;
}

void bt_audio_get_stats(bt_audio_stats_t *out)
{
    uint32_t free_now = (uint32_t)free_heap();
    uint32_t min_free = s_min_free;
    s_min_free = free_now;  // as medidas "desde a última consulta" recomeçam
    out->max_gap_ms = s_max_gap_ms;
    s_max_gap_ms = 0;

    out->memory_pauses = s_heap_pauses;
    out->stream_restarts = s_stream_restarts;
    out->limited_frames = s_limited;
    out->sent_bytes = s_sent_bytes;
    out->free_heap = free_now;
    out->queue_packets = queue_estimate(free_now);
    out->max_queue_packets = queue_estimate(min_free < free_now ? min_free : free_now);
    out->packet_types = s_pkt_types;
    out->audio_mtu = s_audio_mtu;
}

void bt_audio_packet_types_str(uint16_t mask, char *out, size_t size)
{
    // Os bits de 1 Mbps liberam o pacote; os de 2 e 3 Mbps proíbem.
    static const struct {
        uint16_t bit;
        bool allowed_when_set;
        const char *name;
    } types[] = {
        {ESP_BT_ACL_PKT_TYPES_MASK_DM1, true, "DM1"},
        {ESP_BT_ACL_PKT_TYPES_MASK_DH1, true, "DH1"},
        {ESP_BT_ACL_PKT_TYPES_MASK_DM3, true, "DM3"},
        {ESP_BT_ACL_PKT_TYPES_MASK_DH3, true, "DH3"},
        {ESP_BT_ACL_PKT_TYPES_MASK_DM5, true, "DM5"},
        {ESP_BT_ACL_PKT_TYPES_MASK_DH5, true, "DH5"},
        {ESP_BT_ACL_PKT_TYPES_MASK_NO_2_DH1, false, "2-DH1"},
        {ESP_BT_ACL_PKT_TYPES_MASK_NO_2_DH3, false, "2-DH3"},
        {ESP_BT_ACL_PKT_TYPES_MASK_NO_2_DH5, false, "2-DH5"},
        {ESP_BT_ACL_PKT_TYPES_MASK_NO_3_DH1, false, "3-DH1"},
        {ESP_BT_ACL_PKT_TYPES_MASK_NO_3_DH3, false, "3-DH3"},
        {ESP_BT_ACL_PKT_TYPES_MASK_NO_3_DH5, false, "3-DH5"},
    };
    size_t used = 0;
    if (size > 0) {
        out[0] = '\0';
    }
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        bool set = (mask & types[i].bit) != 0;
        if (set == types[i].allowed_when_set && used < size) {
            int n = snprintf(out + used, size - used, "%s%s", used > 0 ? " " : "", types[i].name);
            if (n > 0) {
                used += (size_t)n;
            }
        }
    }
}

bt_audio_link_mode_t bt_audio_get_link_mode(void)
{
    return s_link_mode;
}

const char *bt_audio_link_mode_name(bt_audio_link_mode_t mode)
{
    switch (mode) {
    case BT_AUDIO_LINK_AUTO:
        return "auto (todos os pacotes)";
    case BT_AUDIO_LINK_3M:
        return "3m (só 3 Mbps, mais folga, menos alcance)";
    case BT_AUDIO_LINK_2M:
        return "2m (até 2 Mbps)";
    case BT_AUDIO_LINK_1M:
        return "1m (só 1 Mbps, mais alcance)";
    }
    return "?";
}

bool bt_audio_get_connected(bt_audio_device_t *out)
{
    if (s_state != BT_AUDIO_STATE_CONNECTED && s_state != BT_AUDIO_STATE_STREAMING) {
        return false;
    }
    if (out != NULL) {
        lock();
        *out = s_target;
        unlock();
    }
    return true;
}

bool bt_audio_get_saved(bt_audio_device_t *out)
{
    if (s_lock == NULL) {
        return false;
    }
    lock();
    bool has = s_has_saved;
    if (has && out != NULL) {
        *out = s_saved;
    }
    unlock();
    return has;
}
