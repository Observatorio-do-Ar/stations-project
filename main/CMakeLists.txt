idf_component_register(
    SRCS "camera_stream.c"
    INCLUDE_DIRS "."
    REQUIRES 
        wifi_station 
        nvs_flash
        esp_event
        esp_netif
        camera_service
        mqtt_service
        camera_mqtt_channel
        i2c_bus
        sht30_component
        esp_timer
        clock_sync
        json_serializer
        d7_component
        nvm_service
        log_mqtt_channel
        commands_mqtt_channel
        orchestrator
)
