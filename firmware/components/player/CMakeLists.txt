idf_component_register(SRCS "player.c" "player_cmds.c" "mp3_stream.c" "pcm_ring.c" "minimp3_impl.c"
                       INCLUDE_DIRS "include"
                       PRIV_INCLUDE_DIRS "." "minimp3"
                       PRIV_REQUIRES bt_audio storage nvs_flash esp_timer dev_console)

# O decodificador precisa de otimização: o padrão do projeto (-Og) é para depuração.
# O minimp3 é código de terceiros, sem alterações: os avisos dele ficam desligados.
set_source_files_properties(minimp3_impl.c PROPERTIES COMPILE_OPTIONS "-O2;-w")
set_source_files_properties(mp3_stream.c pcm_ring.c PROPERTIES COMPILE_OPTIONS "-O2")
