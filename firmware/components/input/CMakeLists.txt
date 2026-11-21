idf_component_register(SRCS "input.c" "input_buttons.c" "input_cmds.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_pcnt dev_console)
