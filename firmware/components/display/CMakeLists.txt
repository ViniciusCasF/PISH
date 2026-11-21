idf_component_register(SRCS "display.c" "display_cmds.c" "display_text.c" "fonts.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_lcd esp_driver_spi esp_driver_gpio nvs_flash dev_console)
