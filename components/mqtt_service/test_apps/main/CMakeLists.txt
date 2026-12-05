idf_component_register(
    SRCS "test_app_main.c"
         "mqtt_service_ack_test.c"
    INCLUDE_DIRS "../include"
    REQUIRES mqtt_service wifi_station nvs_flash esp_event esp_netif
)