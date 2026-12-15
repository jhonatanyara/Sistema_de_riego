idf_component_register(
    SRCS "sources/main.c" "sources/agronica.c" "sources/dashboard.c" "sources/wifi_manager.c"
    INCLUDE_DIRS "headers"
    EMBED_FILES "web/index.html"
    REQUIRES esp_http_server esp_wifi esp_netif esp_event nvs_flash app_update esp_adc esp_driver_gpio esp_timer
)
