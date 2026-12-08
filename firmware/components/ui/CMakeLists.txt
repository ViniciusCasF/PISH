idf_component_register(SRCS "ui.c" "ui_cmds.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES bt_audio display input player transfer dev_console)
