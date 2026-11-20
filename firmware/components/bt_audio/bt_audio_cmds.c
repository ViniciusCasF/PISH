// Comandos de teste da Parte 1 no console.
//
//   bt_scan [all]          busca os fones (com "all", todos os dispositivos)
//   bt_connect <n|end.>    conecta pelo número da lista ou pelo endereço
//   bt_status              mostra a conexão e o fone salvo
//   bt_tone [on|off]       liga ou desliga o tom de teste no fone
//   bt_link [auto|3m|2m|1m]   velocidade do link com o fone (mais lento = mais alcance)
//   bt_power [max|auto|baixa] potência de transmissão
//   bt_signal [segundos]   mede a força do sinal do fone
//   bt_disconnect          desconecta e pausa a reconexão automática
//   bt_forget              esquece o fone salvo e o pareamento

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bt_audio.h"
#include "dev_console.h"

#define SCAN_SECONDS       10
#define LIST_MAX           20
#define CONNECT_TIMEOUT_MS 45000

// Tom de teste: 441 Hz cabe certinho em 100 amostras a 44,1 kHz, então a
// tabela repete sem emenda. Volume em cerca de 20% do máximo.
#define TONE_PERIOD        100
#define TONE_AMPLITUDE     6500
#define TONE_PI            3.14159265f

static bt_audio_device_t s_list[LIST_MAX];  // resultado do último bt_scan
static size_t s_list_count;

static int16_t s_tone[TONE_PERIOD];
static size_t s_tone_pos;
static bool s_tone_ready;
static bool s_tone_on;

static const char *name_or_default(const char *name)
{
    return name[0] != '\0' ? name : "(sem nome)";
}

static void print_device(const char *label, const bt_audio_device_t *dev)
{
    char addr[18];
    bt_audio_addr_to_str(dev->addr, addr, sizeof(addr));
    printf("%s%s (%s)\n", label, name_or_default(dev->name), addr);
}

// Fonte de áudio do tom: o mesmo valor nos dois canais.
static int32_t tone_source(uint8_t *buf, int32_t len)
{
    int16_t *out = (int16_t *)buf;
    int32_t frames = len / 4;  // 2 canais x 2 bytes
    for (int32_t i = 0; i < frames; i++) {
        int16_t v = s_tone[s_tone_pos];
        out[2 * i] = v;
        out[2 * i + 1] = v;
        if (++s_tone_pos == TONE_PERIOD) {
            s_tone_pos = 0;
        }
    }
    return frames * 4;
}

static int cmd_bt_scan(int argc, char **argv)
{
    bool all = argc > 1 && strcmp(argv[1], "all") == 0;
    if (argc > 2 || (argc == 2 && !all)) {
        printf("Uso: bt_scan [all]\n");
        return 1;
    }

    printf("Buscando por uns %d s. Deixe o fone no modo de pareamento.\n", SCAN_SECONDS);
    esp_err_t err = bt_audio_scan(SCAN_SECONDS, !all, s_list, LIST_MAX, &s_list_count);
    if (err != ESP_OK) {
        printf("A busca falhou: %s\n", esp_err_to_name(err));
        return 1;
    }
    if (s_list_count == 0) {
        if (all) {
            printf("Nenhum dispositivo encontrado.\n");
        } else {
            printf("Nenhum dispositivo de áudio encontrado. Use \"bt_scan all\" para ver todos.\n");
        }
        return 0;
    }

    printf("\n #  Nome                          Endereço           Sinal\n");
    for (size_t i = 0; i < s_list_count; i++) {
        const bt_audio_device_t *dev = &s_list[i];
        char addr[18];
        char rssi[12];
        bt_audio_addr_to_str(dev->addr, addr, sizeof(addr));
        if (dev->rssi == BT_AUDIO_RSSI_UNKNOWN) {
            snprintf(rssi, sizeof(rssi), "?");
        } else {
            snprintf(rssi, sizeof(rssi), "%d dBm", dev->rssi);
        }
        printf("%2u  %-28.28s  %s  %-8s%s\n", (unsigned)(i + 1), name_or_default(dev->name),
               addr, rssi, (all && dev->is_audio) ? "  áudio" : "");
    }
    printf("\nPara conectar: bt_connect <número>\n");
    return 0;
}

static int cmd_bt_connect(int argc, char **argv)
{
    if (argc != 2) {
        printf("Uso: bt_connect <número da lista do bt_scan | endereço aa:bb:cc:dd:ee:ff>\n");
        return 1;
    }

    uint8_t addr[6];
    const char *name = NULL;
    if (strchr(argv[1], ':') != NULL) {
        if (!bt_audio_str_to_addr(argv[1], addr)) {
            printf("Endereço inválido. Use o formato aa:bb:cc:dd:ee:ff.\n");
            return 1;
        }
    } else {
        char *end = NULL;
        long n = strtol(argv[1], &end, 10);
        if (s_list_count == 0) {
            printf("Rode o bt_scan antes, para ter a lista.\n");
            return 1;
        }
        if (end == argv[1] || *end != '\0' || n < 1 || n > (long)s_list_count) {
            printf("Escolha um número de 1 a %u.\n", (unsigned)s_list_count);
            return 1;
        }
        memcpy(addr, s_list[n - 1].addr, sizeof(addr));
        name = s_list[n - 1].name;
    }

    printf("Conectando. Pode levar até %d s...\n", CONNECT_TIMEOUT_MS / 1000);
    esp_err_t err = bt_audio_connect(addr, name, CONNECT_TIMEOUT_MS);
    if (err == ESP_OK) {
        bt_audio_device_t dev;
        if (bt_audio_get_connected(&dev)) {
            print_device("Conectado: ", &dev);
        }
        printf("Fone salvo. Para ouvir o tom de teste: bt_tone on\n");
        return 0;
    }
    if (err == ESP_ERR_INVALID_STATE) {
        printf("Agora não dá: o Bluetooth está desligado ou buscando dispositivos.\n");
    } else {
        printf("Não conectou (%s). Confira se o fone está ligado, no modo de pareamento e "
               "desconectado do celular, e tente de novo.\n", esp_err_to_name(err));
    }
    return 1;
}

static int cmd_bt_status(int argc, char **argv)
{
    bt_audio_device_t dev;
    printf("Estado:      %s%s\n", bt_audio_state_name(bt_audio_get_state()),
           bt_audio_is_scanning() ? " (buscando)" : "");
    if (bt_audio_get_connected(&dev)) {
        print_device("Conectado:   ", &dev);
    }
    if (bt_audio_get_saved(&dev)) {
        print_device("Fone salvo:  ", &dev);
        printf("Reconexão:   %s\n", bt_audio_is_auto_reconnect() ? "automática" : "pausada (bt_disconnect)");
    } else {
        printf("Fone salvo:  nenhum\n");
    }
    printf("Tom:         %s\n", s_tone_on ? "ligado" : "desligado");
    printf("Link:        %s\n", bt_audio_link_mode_name(bt_audio_get_link_mode()));
    printf("Potência:    %s\n", bt_audio_power_name(bt_audio_get_power()));
    bt_audio_stats_t stats;
    bt_audio_get_stats(&stats);
    if (stats.packet_types != 0) {
        char names[96];
        bt_audio_packet_types_str(stats.packet_types, names, sizeof(names));
        printf("Pacotes:     %s\n", names);
    }
    if (stats.audio_mtu != 0) {
        printf("Pacote máx.: %u bytes de áudio\n", (unsigned)stats.audio_mtu);
    }
    printf("Fila agora:  %lu pacotes (estimativa)\n", (unsigned long)stats.queue_packets);
    printf("Fila cheia:  %lu pausas, %lu reinícios do envio (sinal fraco)\n",
           (unsigned long)stats.memory_pauses, (unsigned long)stats.stream_restarts);
    printf("Memória:     %lu bytes livres\n", (unsigned long)stats.free_heap);
    printf("Para ver o envio segundo a segundo: diag\n");
    return 0;
}

static int cmd_bt_tone(int argc, char **argv)
{
    bool on = argc < 2 || strcmp(argv[1], "on") == 0;
    if (argc > 2 || (argc == 2 && !on && strcmp(argv[1], "off") != 0)) {
        printf("Uso: bt_tone [on|off]\n");
        return 1;
    }

    if (!on) {
        // Só para o envio se o tom for a fonte atual, para não cortar a música.
        if (bt_audio_get_source() == tone_source) {
            bt_audio_stop();
            bt_audio_set_source(NULL);
        }
        s_tone_on = false;
        printf("Tom desligado.\n");
        return 0;
    }

    if (!s_tone_ready) {
        for (int i = 0; i < TONE_PERIOD; i++) {
            s_tone[i] = (int16_t)(TONE_AMPLITUDE * sinf(2.0f * TONE_PI * (float)i / TONE_PERIOD));
        }
        s_tone_ready = true;
    }
    bt_audio_set_source(tone_source);
    esp_err_t err = bt_audio_start();
    if (err != ESP_OK) {
        printf("Não foi possível ligar o tom: %s\n", esp_err_to_name(err));
        return 1;
    }
    s_tone_on = true;

    bt_audio_state_t state = bt_audio_get_state();
    if (state == BT_AUDIO_STATE_CONNECTED || state == BT_AUDIO_STATE_STREAMING) {
        printf("Tom de 441 Hz ligado. Deve começar no fone em 1 ou 2 s.\n");
    } else {
        printf("Tom ligado. Ele começa quando o fone conectar.\n");
    }
    return 0;
}

static int cmd_bt_link(int argc, char **argv)
{
    if (argc == 2) {
        bt_audio_link_mode_t mode;
        if (strcmp(argv[1], "auto") == 0) {
            mode = BT_AUDIO_LINK_AUTO;
        } else if (strcmp(argv[1], "3m") == 0) {
            mode = BT_AUDIO_LINK_3M;
        } else if (strcmp(argv[1], "2m") == 0) {
            mode = BT_AUDIO_LINK_2M;
        } else if (strcmp(argv[1], "1m") == 0) {
            mode = BT_AUDIO_LINK_1M;
        } else {
            printf("Uso: bt_link [auto|3m|2m|1m]\n");
            return 1;
        }
        bt_audio_set_link_mode(mode);
    } else if (argc > 2) {
        printf("Uso: bt_link [auto|3m|2m|1m]\n");
        return 1;
    }
    printf("Link: %s\n", bt_audio_link_mode_name(bt_audio_get_link_mode()));
    printf("1m alcança mais longe, mas ocupa mais o rádio; 3m só funciona se o fone aceitar 3 Mbps\n"
           "(veja os pacotes aceitos em bt_status). Vale na hora; volta ao 2m ao reiniciar.\n");
    return 0;
}

static int cmd_bt_power(int argc, char **argv)
{
    if (argc == 2) {
        bt_audio_power_t power;
        if (strcmp(argv[1], "max") == 0) {
            power = BT_AUDIO_POWER_MAX;
        } else if (strcmp(argv[1], "auto") == 0) {
            power = BT_AUDIO_POWER_AUTO;
        } else if (strcmp(argv[1], "baixa") == 0) {
            power = BT_AUDIO_POWER_LOW;
        } else {
            printf("Uso: bt_power [max|auto|baixa]\n");
            return 1;
        }
        esp_err_t err = bt_audio_set_power(power);
        if (err != ESP_OK) {
            printf("Não foi possível mudar a potência: %s\n", esp_err_to_name(err));
            return 1;
        }
    } else if (argc > 2) {
        printf("Uso: bt_power [max|auto|baixa]\n");
        return 1;
    }
    printf("Potência: %s\n", bt_audio_power_name(bt_audio_get_power()));
    printf("Pode valer só na próxima conexão: rode bt_disconnect e bt_connect. Volta ao max ao reiniciar.\n");
    return 0;
}

// Mede o sinal uma vez por segundo, para comparar posições da antena.
static int cmd_bt_signal(int argc, char **argv)
{
    long seconds = 10;
    if (argc == 2) {
        char *end = NULL;
        seconds = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || seconds < 1 || seconds > 120) {
            printf("Uso: bt_signal [segundos, de 1 a 120]\n");
            return 1;
        }
    } else if (argc > 2) {
        printf("Uso: bt_signal [segundos]\n");
        return 1;
    }

    printf("Sinal do fone (0 dB = forte; quanto mais negativo, mais fraco):\n");
    int sum = 0;
    int count = 0;
    int worst = 0;
    for (long i = 0; i < seconds; i++) {
        int8_t delta = 0;
        esp_err_t err = bt_audio_read_signal(&delta);
        if (err == ESP_ERR_INVALID_STATE) {
            printf("O fone não está conectado.\n");
            return 1;
        }
        if (err != ESP_OK) {
            printf("%3ld s: sem leitura (%s)\n", i + 1, esp_err_to_name(err));
        } else {
            const char *label = delta >= -5 ? "forte" : delta >= -15 ? "bom" : delta >= -25 ? "fraco" : "no limite";
            char bar[41];
            int len = 40 + delta;  // -40 dB ou menos: barra vazia
            if (len < 0) {
                len = 0;
            } else if (len > 40) {
                len = 40;
            }
            memset(bar, '#', (size_t)len);
            bar[len] = '\0';
            printf("%3ld s: %4d dB  %-40s %s\n", i + 1, delta, bar, label);
            sum += delta;
            count++;
            if (delta < worst) {
                worst = delta;
            }
        }
        fflush(stdout);  // mostra na hora o que já foi escrito
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    if (count > 0) {
        printf("Média: %d dB, pior: %d dB (%d leituras)\n", sum / count, worst, count);
    }
    return 0;
}

static int cmd_bt_disconnect(int argc, char **argv)
{
    esp_err_t err = bt_audio_disconnect();
    if (err != ESP_OK) {
        printf("Não foi possível desconectar: %s\n", esp_err_to_name(err));
        return 1;
    }
    s_tone_on = false;
    printf("Desconectando. A reconexão automática fica pausada até o próximo bt_connect "
           "ou até reiniciar a placa.\n");
    return 0;
}

static int cmd_bt_forget(int argc, char **argv)
{
    esp_err_t err = bt_audio_forget();
    if (err != ESP_OK) {
        printf("Não foi possível esquecer o fone: %s\n", esp_err_to_name(err));
        return 1;
    }
    s_tone_on = false;
    printf("Fone esquecido. Para conectar de novo: bt_scan e bt_connect.\n");
    return 0;
}

esp_err_t bt_audio_register_commands(void)
{
    static const esp_console_cmd_t commands[] = {
        {.command = "bt_scan", .hint = "[all]",
         .help = "Busca os fones Bluetooth (com \"all\", mostra todos os dispositivos)",
         .func = &cmd_bt_scan},
        {.command = "bt_connect", .hint = "<número | aa:bb:cc:dd:ee:ff>",
         .help = "Pareia e conecta ao fone escolhido na lista do bt_scan",
         .func = &cmd_bt_connect},
        {.command = "bt_status",
         .help = "Mostra a conexão, o fone salvo e o tom de teste",
         .func = &cmd_bt_status},
        {.command = "bt_tone", .hint = "[on|off]",
         .help = "Liga ou desliga o tom de teste de 441 Hz no fone",
         .func = &cmd_bt_tone},
        {.command = "bt_disconnect",
         .help = "Desconecta o fone e pausa a reconexão automática",
         .func = &cmd_bt_disconnect},
        {.command = "bt_forget",
         .help = "Esquece o fone salvo e o pareamento",
         .func = &cmd_bt_forget},
        {.command = "bt_signal", .hint = "[segundos]",
         .help = "Mede a força do sinal do fone uma vez por segundo (padrão: 10 s)",
         .func = &cmd_bt_signal},
        {.command = "bt_power", .hint = "[max|auto|baixa]",
         .help = "Potência de transmissão: max (+9 dBm), auto (o fone regula) ou baixa (teste de perto)",
         .func = &cmd_bt_power},
        {.command = "bt_link", .hint = "[auto|3m|2m|1m]",
         .help = "Mostra ou muda a velocidade do link com o fone (3m = mais folga, 1m = mais alcance)",
         .func = &cmd_bt_link},
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        esp_err_t err = dev_console_register(&commands[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
