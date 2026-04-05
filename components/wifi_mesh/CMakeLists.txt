idf_component_register(SRCS "wifi_mesh.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_wifi nvs_flash esp_netif web_server)