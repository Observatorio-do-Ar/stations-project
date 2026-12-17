idf_component_register(
    SRCS "orchestrator_fsm.c" "orchestrator.c"
    INCLUDE_DIRS "include"
    REQUIRES
        esp_netif
        esp_wifi
        mqtt
        esp_event 
        esp_timer
        wifi_station
        commands_mqtt_channel
        monitoring_mqtt_channel
        camera_mqtt_channel
        d7_component
        sht30_component
        log_mqtt_channel
        json_serializer
        clock_sync
        storage_service
        camera_service
)
