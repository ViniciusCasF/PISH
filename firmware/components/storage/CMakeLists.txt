idf_component_register(SRCS "storage.c" "storage_tracks.c" "storage_cmds.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES fatfs sdmmc esp_driver_sdspi esp_driver_spi esp_driver_gpio
                                     esp_timer dev_console)
