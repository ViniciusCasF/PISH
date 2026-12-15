idf_component_register(SRCS "hw_check.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_driver_gpio esp_rom dev_console display input storage)
