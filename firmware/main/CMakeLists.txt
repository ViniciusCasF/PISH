idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES bt_audio dev_console nvs_flash player storage)
