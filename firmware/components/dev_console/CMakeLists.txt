idf_component_register(SRCS "dev_console.c"
                       INCLUDE_DIRS "include"
                       REQUIRES console
                       PRIV_REQUIRES esp_app_format esp_hw_support heap spi_flash)
