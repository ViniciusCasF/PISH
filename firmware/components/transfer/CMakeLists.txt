idf_component_register(SRCS "transfer.c" "transfer_cmds.c" "api.c" "wifi_link.c" "library.c" "session.c"
                            "sha256.c" "tjson.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_wifi esp_netif esp_event esp_http_server esp_timer esp_app_format lwip
                                     nvs_flash storage player dev_console)

# O SHA-256 roda a cada byte recebido: otimizado, como o decodificador de MP3.
set_source_files_properties(sha256.c PROPERTIES COMPILE_OPTIONS "-O2")
