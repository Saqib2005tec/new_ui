idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES uart_manager wifi_mesh nvs_flash web_server ) 