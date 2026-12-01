idf_component_register(
    SRCS "test_app_main.c"
         "monitoring_channel_test.c"
    INCLUDE_DIRS "."
    REQUIRES monitoring_mqtt_channel mqtt_service wifi_station
             nvs_flash esp_event esp_netif esp_timer
)