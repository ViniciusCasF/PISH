idf_component_register(SRCS "bt_audio.c" "bt_audio_cmds.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES bt nvs_flash dev_console)
