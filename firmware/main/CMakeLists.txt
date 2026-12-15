idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES bt_audio dev_console display hw_check input nvs_flash player storage transfer ui)
