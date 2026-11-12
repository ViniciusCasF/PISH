// Conexão com o fone Bluetooth (Parte 1).
//
// Busca os dispositivos, pareia e conecta o fone por A2DP e envia o áudio
// gerado pela fonte registrada (PCM de 16 bits, estéreo, 44,1 kHz). Guarda
// o último fone conectado na NVS e reconecta sozinho ao ligar e quando a
// conexão cai.
//
// Uso:
//   1. bt_audio_init() liga o Bluetooth. Se houver um fone salvo, já tenta
//      reconectar.
//   2. bt_audio_scan() busca os fones, e bt_audio_connect() conecta o escolhido.
//   3. bt_audio_set_source() registra quem gera o áudio, e bt_audio_start()
//      começa a enviar. O envio recomeça sozinho depois de uma reconexão.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BT_AUDIO_NAME_MAX     64      // tamanho do nome, com o '\0'
#define BT_AUDIO_SAMPLE_RATE  44100   // taxa do áudio enviado ao fone
#define BT_AUDIO_RSSI_UNKNOWN (-128)  // sinal não informado pelo dispositivo

typedef struct {
    uint8_t addr[6];              // endereço Bluetooth
    char name[BT_AUDIO_NAME_MAX]; // vazio se o dispositivo não informou
    int8_t rssi;                  // força do sinal em dBm
    uint32_t cod;                 // classe do dispositivo (Class of Device)
    bool is_audio;                // fone, caixa de som ou outro aparelho de áudio
} bt_audio_device_t;

typedef enum {
    BT_AUDIO_STATE_OFF,           // Bluetooth desligado
    BT_AUDIO_STATE_DISCONNECTED,  // ligado, sem fone
    BT_AUDIO_STATE_CONNECTING,    // conectando ao fone
    BT_AUDIO_STATE_CONNECTED,     // conectado, sem enviar áudio
    BT_AUDIO_STATE_STREAMING,     // enviando áudio
} bt_audio_state_t;

// Fonte de áudio: preenche buf com até len bytes de PCM (16 bits, estéreo
// intercalado, 44,1 kHz) e devolve quantos bytes preencheu. O que faltar
// vira silêncio. Roda na tarefa do Bluetooth: precisa ser rápida e não pode
// bloquear.
typedef int32_t (*bt_audio_source_t)(uint8_t *buf, int32_t len);

// Liga o Bluetooth Clássico e o A2DP. Se houver um fone salvo, tenta
// reconectar a cada 10 s.
esp_err_t bt_audio_init(void);

// Busca dispositivos por cerca de "seconds" segundos (mais o tempo de ler os
// nomes) e devolve até "max" resultados em "out", do sinal mais forte para o
// mais fraco. Com only_audio, devolve só os aparelhos de áudio. Bloqueia até
// a busca terminar.
esp_err_t bt_audio_scan(uint32_t seconds, bool only_audio,
                        bt_audio_device_t *out, size_t max, size_t *count);

// Conecta ao fone do endereço "addr". O nome é opcional (pode ser NULL).
// Se já houver outro fone conectado, desconecta dele antes.
// Com timeout_ms = 0, só faz o pedido e volta na hora. Senão, espera e
// devolve ESP_OK (conectou), ESP_FAIL (não conectou) ou ESP_ERR_TIMEOUT.
esp_err_t bt_audio_connect(const uint8_t addr[6], const char *name, uint32_t timeout_ms);

// Desconecta e desliga a reconexão automática até o próximo
// bt_audio_connect() ou até reiniciar a placa.
esp_err_t bt_audio_disconnect(void);

// Desconecta, apaga o fone salvo e o pareamento.
esp_err_t bt_audio_forget(void);

// Registra a fonte de áudio (NULL = silêncio) e devolve a atual.
void bt_audio_set_source(bt_audio_source_t source);
bt_audio_source_t bt_audio_get_source(void);

// Começa ou para o envio do áudio. Se o fone ainda não estiver conectado,
// o envio começa quando ele conectar.
esp_err_t bt_audio_start(void);
esp_err_t bt_audio_stop(void);

bt_audio_state_t bt_audio_get_state(void);
const char *bt_audio_state_name(bt_audio_state_t state);
bool bt_audio_is_scanning(void);
bool bt_audio_is_auto_reconnect(void);

// Tipos de pacote do link com o fone. Os modos mais lentos usam uma modulação
// mais robusta e alcançam mais longe, mas ocupam o rádio por mais tempo.
typedef enum {
    BT_AUDIO_LINK_AUTO,  // todos os tipos de pacote (padrão do Bluetooth)
    BT_AUDIO_LINK_3M,    // só 3 Mbps: só funciona se o fone aceitar essa velocidade
    BT_AUDIO_LINK_2M,    // até 2 Mbps (padrão da pulseira)
    BT_AUDIO_LINK_1M,    // só 1 Mbps, a modulação básica (o que mais alcança)
} bt_audio_link_mode_t;

// Muda o modo do link. Se o fone estiver conectado, vale na hora; senão, na
// próxima conexão. Volta ao padrão quando a placa reinicia.
esp_err_t bt_audio_set_link_mode(bt_audio_link_mode_t mode);
bt_audio_link_mode_t bt_audio_get_link_mode(void);
const char *bt_audio_link_mode_name(bt_audio_link_mode_t mode);

// Potência de transmissão do Bluetooth.
typedef enum {
    BT_AUDIO_POWER_MAX,   // fixa em +9 dBm, o máximo (padrão da pulseira)
    BT_AUDIO_POWER_AUTO,  // de +3 a +9 dBm: o fone pede mais ou menos potência
    BT_AUDIO_POWER_LOW,   // fixa em 0 dBm: para testar com o fone bem perto
} bt_audio_power_t;

// Muda a potência. Pode valer só a partir da próxima conexão. Volta ao padrão
// quando a placa reinicia.
esp_err_t bt_audio_set_power(bt_audio_power_t power);
bt_audio_power_t bt_audio_get_power(void);
const char *bt_audio_power_name(bt_audio_power_t power);

// Medidas do envio do áudio, para achar onde ele trava. Os contadores só
// crescem; as medidas "desde a última consulta" recomeçam a cada chamada.
typedef struct {
    uint32_t memory_pauses;    // vezes que o envio pausou porque a fila do Bluetooth encheu a memória
    uint32_t stream_restarts;  // vezes que o envio foi reiniciado para destravar
    uint32_t limited_frames;   // quadros negados porque a pilha pediu áudio mais rápido que o tempo real
    uint32_t sent_bytes;       // bytes de áudio (PCM) entregues à pilha Bluetooth
    uint32_t free_heap;        // memória livre agora, em bytes
    uint32_t queue_packets;    // pacotes na fila do Bluetooth agora (estimado pela memória)
    uint32_t max_queue_packets;  // maior fila desde a última consulta
    uint32_t max_gap_ms;       // maior intervalo entre dois pedidos de áudio desde a última consulta
    uint16_t packet_types;     // pacotes que o link aceitou (máscara do HCI); 0 = ainda não informado
    uint16_t audio_mtu;        // maior pacote de áudio que o fone aceita, em bytes; 0 = desconectado
} bt_audio_stats_t;
void bt_audio_get_stats(bt_audio_stats_t *out);

// Escreve os nomes dos pacotes de uma máscara do HCI, como "DH5 2-DH5 3-DH5".
void bt_audio_packet_types_str(uint16_t mask, char *out, size_t size);

// Lê a força do sinal que chega do fone, como diferença em dB para a faixa
// ideal de recepção do Bluetooth: 0 = sinal forte; quanto mais negativo, mais
// fraco. Serve para comparar posições da antena. Só com o fone conectado.
esp_err_t bt_audio_read_signal(int8_t *delta_db);

// Copia o fone conectado ou o salvo. Devolvem false se não houver.
bool bt_audio_get_connected(bt_audio_device_t *out);
bool bt_audio_get_saved(bt_audio_device_t *out);

// Endereço em texto, no formato aa:bb:cc:dd:ee:ff (str com 18 bytes ou mais).
void bt_audio_addr_to_str(const uint8_t addr[6], char *str, size_t size);
bool bt_audio_str_to_addr(const char *str, uint8_t addr[6]);

// Registra os comandos de teste no console: bt_scan, bt_connect, bt_status,
// bt_tone, bt_link, bt_power, bt_signal, bt_disconnect e bt_forget. Chame depois de dev_console_init().
esp_err_t bt_audio_register_commands(void);

#ifdef __cplusplus
}
#endif
