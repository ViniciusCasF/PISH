// Comandos de teste do player (Parte 2).
//
//   tracks                 lista as músicas do cartão
//   playlists              lista as playlists (pastas do cartão)
//   pl <n> [aleatorio]     toca a playlist n (em ordem ou aleatória)
//   rescan                 monta o cartão e atualiza a lista
//   play [n]               toca a música n, continua a pausada ou retoma a última
//   pause, stop            pausa ou para
//   next, prev             próxima ou anterior
//   vol [0-100]            mostra ou muda o volume
//   radio [on|off]         modo rádio: a música segue o relógio, mesmo sem sinal
//   status                 música, tempo, formato e engasgos
//   diag [segundos]        mostra a cada segundo onde o áudio está travando
//   mp3_info <n> [full]    formato e velocidade de decodificação de uma música

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bt_audio.h"
#include "dev_console.h"
#include "player.h"

static void format_time(uint32_t ms, char *out, size_t size)
{
    uint32_t s = ms / 1000;
    snprintf(out, size, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

// Lê o número da música (1 = primeira). Devolve -1 se for inválido.
static int parse_track(const char *arg)
{
    char *end = NULL;
    long n = strtol(arg, &end, 10);
    size_t count = player_track_count();
    if (end == arg || *end != '\0' || n < 1 || (size_t)n > count) {
        if (count == 0) {
            printf("Nenhuma música na lista. Coloque arquivos .mp3 no cartão e rode rescan.\n");
        } else {
            printf("Escolha uma música de 1 a %u (veja com tracks).\n", (unsigned)count);
        }
        return -1;
    }
    return (int)n - 1;
}

static int report(esp_err_t err)
{
    if (err == ESP_ERR_INVALID_STATE) {
        printf("O player não iniciou. Veja o log do começo.\n");
        return 1;
    }
    if (err != ESP_OK) {
        printf("Erro: %s\n", esp_err_to_name(err));
        return 1;
    }
    return 0;
}

static int cmd_tracks(int argc, char **argv)
{
    size_t count = player_track_count();
    if (count == 0) {
        printf("Nenhuma música na lista. Coloque arquivos .mp3 no cartão e rode rescan.\n");
        return 0;
    }
    player_status_t st;
    player_get_status(&st);
    for (size_t i = 0; i < count; i++) {
        char name[96];
        if (player_track_name(i, name, sizeof(name))) {
            printf("%c %3u  %s\n", (int)i == st.track ? '>' : ' ', (unsigned)(i + 1), name);
        }
    }
    printf("%u músicas. Para tocar: play <número>\n", (unsigned)count);
    return 0;
}

static int cmd_playlists(int argc, char **argv)
{
    size_t count = player_playlist_count();
    if (count == 0) {
        printf("Nenhuma playlist. Coloque pastas com arquivos .mp3 no cartão e rode rescan.\n");
        return 0;
    }
    player_status_t st;
    player_get_status(&st);
    for (size_t i = 0; i < count; i++) {
        char name[64];
        size_t tracks = 0;
        if (player_playlist_info(i, name, sizeof(name), &tracks)) {
            printf("%c %3u  %s (%u músicas)\n", (int)i == st.playlist && st.queue_len > 0 ? '>' : ' ',
                   (unsigned)(i + 1), name, (unsigned)tracks);
        }
    }
    printf("Para tocar: pl <número> (ou pl <número> aleatorio)\n");
    return 0;
}

static int cmd_pl(int argc, char **argv)
{
    bool shuffle = argc == 3 && strcmp(argv[2], "aleatorio") == 0;
    if (argc < 2 || argc > 3 || (argc == 3 && !shuffle)) {
        printf("Uso: pl <número> [aleatorio]\n");
        return 1;
    }
    char *end = NULL;
    long n = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || n < 1 || (size_t)n > player_playlist_count()) {
        printf("Escolha uma playlist de 1 a %u (veja com playlists).\n", (unsigned)player_playlist_count());
        return 1;
    }
    return report(player_play_playlist((size_t)n - 1, -1, shuffle));
}

static int cmd_rescan(int argc, char **argv)
{
    printf("Lendo o cartão...\n");
    esp_err_t err = player_load_tracks();
    if (err != ESP_OK) {
        printf("Não deu para ler o cartão (%s). Confira o cartão e os fios.\n", esp_err_to_name(err));
        return 1;
    }
    printf("%u músicas. Veja a lista com tracks.\n", (unsigned)player_track_count());
    return 0;
}

static int cmd_play(int argc, char **argv)
{
    if (argc > 2) {
        printf("Uso: play [número]\n");
        return 1;
    }
    int index = -1;
    if (argc == 2) {
        index = parse_track(argv[1]);
        if (index < 0) {
            return 1;
        }
    }
    return report(player_play(index));
}

static int cmd_pause(int argc, char **argv)
{
    return report(player_pause());
}

static int cmd_stop(int argc, char **argv)
{
    return report(player_stop());
}

static int cmd_next(int argc, char **argv)
{
    return report(player_next());
}

static int cmd_prev(int argc, char **argv)
{
    return report(player_prev());
}

static int cmd_vol(int argc, char **argv)
{
    if (argc == 2) {
        char *end = NULL;
        long v = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || player_set_volume((int)v) != ESP_OK) {
            printf("Use um volume de 0 a 100.\n");
            return 1;
        }
    } else if (argc > 2) {
        printf("Uso: vol [0-100]\n");
        return 1;
    }
    printf("Volume: %d\n", player_get_volume());
    return 0;
}

static int cmd_radio(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "on") == 0) {
        player_set_radio(true);
    } else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        player_set_radio(false);
    } else if (argc != 1) {
        printf("Uso: radio [on|off]\n");
        return 1;
    }
    if (player_get_radio()) {
        printf("Modo rádio ligado: a música segue o relógio. Se o sinal cair, o trecho é perdido.\n");
    } else {
        printf("Modo rádio desligado: a música espera o sinal voltar.\n");
    }
    return 0;
}

static int cmd_status(int argc, char **argv)
{
    static const char *const states[] = {"parado", "tocando", "pausado"};
    player_status_t st;
    player_get_status(&st);

    printf("Estado:      %s\n", states[st.state]);
    if (st.queue_len > 0) {
        printf("Playlist:    %s (%u músicas%s)\n", st.playlist_name, (unsigned)st.queue_len,
               st.shuffle ? ", aleatória" : "");
    }
    if (st.track >= 0) {
        printf("Música:      %d de %u: %s\n", st.queue_pos + 1, (unsigned)st.queue_len, st.name);
    } else {
        printf("Música:      nenhuma (%u na lista)\n", (unsigned)st.track_count);
    }
    if (st.state != PLAYER_STOPPED) {
        char pos[16];
        char dur[16];
        format_time(st.position_ms, pos, sizeof(pos));
        format_time(st.duration_ms, dur, sizeof(dur));
        printf("Tempo:       %s de %s\n", pos, dur);
        printf("Formato:     %lu Hz, %s, %u kbps\n", (unsigned long)st.sample_rate,
               st.channels == 1 ? "mono" : "estéreo", (unsigned)st.bitrate_kbps);
        printf("Buffer:      %lu ms\n", (unsigned long)st.buffer_ms);
    }
    printf("Volume:      %d\n", st.volume);
    printf("Engasgos:    %lu\n", (unsigned long)st.underruns);
    printf("Modo rádio:  %s, %lu,%lu s pulados sem sinal\n", st.radio ? "ligado" : "desligado",
           (unsigned long)(st.dropped_ms / 1000), (unsigned long)(st.dropped_ms % 1000 / 100));
    printf("Pilha livre: %lu bytes (tarefa do player)\n", (unsigned long)st.stack_free);
    return 0;
}

// Mostra, segundo a segundo, cada etapa do caminho do áudio: o player (buffer
// e engasgos), a entrega à pilha Bluetooth e a fila de envio até o fone.
static int cmd_diag(int argc, char **argv)
{
    long seconds = 10;
    if (argc == 2) {
        char *end = NULL;
        seconds = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || seconds < 1 || seconds > 120) {
            printf("Uso: diag [segundos, de 1 a 120]\n");
            return 1;
        }
    } else if (argc > 2) {
        printf("Uso: diag [segundos]\n");
        return 1;
    }
    if (bt_audio_get_state() != BT_AUDIO_STATE_STREAMING) {
        printf("O áudio não está sendo enviado ao fone. Rode play (ou bt_tone on) antes.\n");
        return 1;
    }

    bt_audio_stats_t bt;
    player_status_t st;
    bt_audio_get_stats(&bt);  // zera as medidas "desde a última consulta"
    player_get_status(&st);
    uint32_t sent = bt.sent_bytes;
    uint32_t pauses = bt.memory_pauses;
    uint32_t underruns = st.underruns;
    uint32_t dropped = st.dropped_ms;
    bool playing = st.state == PLAYER_PLAYING;
    bool bad_queue = false;
    bool bad_buffer = false;
    bool bad_gap = false;

    printf("seg  enviado  fila  intervalo  sinal  buffer  engasgos  pulado  pausas\n");
    for (long i = 1; i <= seconds; i++) {
        TickType_t start = xTaskGetTickCount();
        fflush(stdout);  // mostra na hora o que já foi escrito
        vTaskDelay(pdMS_TO_TICKS(1000));
        int8_t delta = 0;
        bool has_signal = bt_audio_read_signal(&delta) == ESP_OK;
        uint32_t elapsed_ms = (uint32_t)((xTaskGetTickCount() - start) * portTICK_PERIOD_MS);
        bt_audio_get_stats(&bt);
        player_get_status(&st);

        // 44,1 kHz estéreo de 16 bits: 176,4 bytes por milissegundo.
        uint32_t percent = elapsed_ms > 0
                               ? (uint32_t)((uint64_t)(bt.sent_bytes - sent) * 1000 / ((uint64_t)elapsed_ms * 1764))
                               : 0;
        uint32_t new_pauses = bt.memory_pauses - pauses;
        char signal[8] = "   -";
        if (has_signal) {
            snprintf(signal, sizeof(signal), "%4d", (int)delta);
        }
        printf("%3ld  %6lu%%  %4lu  %6lu ms  %s  %3lu ms  %8lu  %3lu ms  %6lu\n", i,
               (unsigned long)percent, (unsigned long)bt.max_queue_packets, (unsigned long)bt.max_gap_ms,
               signal, (unsigned long)st.buffer_min_ms, (unsigned long)(st.underruns - underruns),
               (unsigned long)(st.dropped_ms - dropped), (unsigned long)new_pauses);

        bad_queue = bad_queue || bt.max_queue_packets >= 6 || bt.memory_pauses != pauses;
        bad_buffer = bad_buffer || (playing && st.underruns != underruns);
        bad_gap = bad_gap || bt.max_gap_ms >= 80;
        sent = bt.sent_bytes;
        pauses = bt.memory_pauses;
        underruns = st.underruns;
        dropped = st.dropped_ms;
        if (bt_audio_get_state() != BT_AUDIO_STATE_STREAMING) {
            printf("O envio do áudio parou.\n");
            break;
        }
    }

    printf("\nComo ler: enviado = áudio entregue ao Bluetooth (100%% é o normal); fila = pacotes\n"
           "esperando o fone receber (o normal é de 0 a 3); intervalo = maior espera entre dois\n"
           "pedidos de áudio (o normal é uns 30 ms); sinal = 0 é forte, negativo é fraco;\n"
           "buffer = menor nível do buffer do player (só zera se o cartão ou o MP3 atrasar);\n"
           "pulado = música pulada pelo modo rádio; pausas = vezes que a fila encheu a memória.\n");
    if (bad_queue) {
        printf("Resultado: a fila cresceu. O áudio sai da placa, mas o fone não recebe rápido o\n"
               "bastante: o problema está no rádio (sinal, potência ou modo do link).\n");
    } else if (bad_buffer) {
        printf("Resultado: o buffer do player esvaziou. O atraso está na leitura do cartão ou na\n"
               "decodificação do MP3, e não no Bluetooth.\n");
    } else if (bad_gap) {
        printf("Resultado: a pilha Bluetooth demorou para pedir áudio. Algo está segurando o\n"
               "processador (gravação na memória flash, por exemplo).\n");
    } else {
        printf("Resultado: a placa entregou todo o áudio no tempo certo. Se ainda travou, a perda\n"
               "acontece no ar ou dentro do fone: teste bt_power auto, bt_link auto e outro fone.\n");
    }
    return 0;
}

static int cmd_mp3_info(int argc, char **argv)
{
    bool full = argc == 3 && strcmp(argv[2], "full") == 0;
    if (argc < 2 || argc > 3 || (argc == 3 && !full)) {
        printf("Uso: mp3_info <número> [full]\n");
        return 1;
    }
    int index = parse_track(argv[1]);
    if (index < 0) {
        return 1;
    }
    char name[96];
    player_track_name((size_t)index, name, sizeof(name));
    printf("Analisando %s (%s)...\n", name, full ? "arquivo inteiro" : "primeiros 10 s");

    player_file_info_t info;
    esp_err_t err = player_file_info((size_t)index, full ? 0 : 10000, &info);
    if (err == ESP_ERR_INVALID_STATE) {
        printf("Pare a música antes (stop).\n");
        return 1;
    }
    if (err == ESP_ERR_INVALID_RESPONSE) {
        printf("O arquivo não é um MP3 válido ou está com defeito.\n");
        return 1;
    }
    if (err != ESP_OK) {
        printf("Não foi possível ler o arquivo: %s\n", esp_err_to_name(err));
        return 1;
    }

    char dur[16];
    format_time(info.duration_ms, dur, sizeof(dur));
    printf("Taxa:        %lu Hz%s\n", (unsigned long)info.sample_rate,
           info.sample_rate == 44100 ? "" : " (convertida para 44100 Hz no envio)");
    printf("Canais:      %s\n", info.channels == 1 ? "1 (mono)" : "2 (estéreo)");
    printf("Bitrate:     %u kbps%s\n", (unsigned)info.bitrate_kbps, info.vbr ? " (média, VBR)" : "");
    printf("Duração:     %s\n", dur);
    if (info.decode_time_ms > 0) {
        unsigned long speed10 = (unsigned long)info.decoded_ms * 10 / info.decode_time_ms;
        printf("Decodificou: %lu ms de áudio em %lu ms (%lu,%lu vezes o tempo real)\n",
               (unsigned long)info.decoded_ms, (unsigned long)info.decode_time_ms, speed10 / 10,
               speed10 % 10);
    }
    if (full) {
        printf("Quadros:     %lu, %s\n", (unsigned long)info.frames,
               info.complete ? "arquivo lido até o fim" : "parou antes do fim");
    }
    return 0;
}

esp_err_t player_register_commands(void)
{
    static const esp_console_cmd_t commands[] = {
        {.command = "tracks", .help = "Lista as músicas do cartão", .func = &cmd_tracks},
        {.command = "playlists", .help = "Lista as playlists (a primeira tem todas; depois, uma por pasta)",
         .func = &cmd_playlists},
        {.command = "pl", .hint = "<número> [aleatorio]", .help = "Toca uma playlist, em ordem ou aleatória",
         .func = &cmd_pl},
        {.command = "rescan", .help = "Monta o cartão e atualiza a lista de músicas", .func = &cmd_rescan},
        {.command = "play", .hint = "[número]",
         .help = "Toca a música escolhida; sem número, continua de onde parou", .func = &cmd_play},
        {.command = "pause", .help = "Pausa a música", .func = &cmd_pause},
        {.command = "stop", .help = "Para a música (o próximo play começa do início)", .func = &cmd_stop},
        {.command = "next", .help = "Próxima música", .func = &cmd_next},
        {.command = "prev", .help = "Música anterior (depois de 3 s, volta ao começo da atual)",
         .func = &cmd_prev},
        {.command = "vol", .hint = "[0-100]", .help = "Mostra ou muda o volume", .func = &cmd_vol},
        {.command = "radio", .hint = "[on|off]",
         .help = "Modo rádio: a música segue o relógio, mesmo sem sinal (padrão: on)",
         .func = &cmd_radio},
        {.command = "status", .help = "Mostra a música, o tempo, o formato e os engasgos",
         .func = &cmd_status},
        {.command = "diag", .hint = "[segundos]",
         .help = "Mostra a cada segundo onde o áudio trava: player, Bluetooth ou rádio (padrão: 10 s)",
         .func = &cmd_diag},
        {.command = "mp3_info", .hint = "<número> [full]",
         .help = "Mostra o formato de uma música e mede a velocidade de decodificação",
         .func = &cmd_mp3_info},
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        esp_err_t err = dev_console_register(&commands[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}
