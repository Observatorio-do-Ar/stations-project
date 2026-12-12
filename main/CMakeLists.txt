idf_component_register(
    SRCS "main_app.c"
    INCLUDE_DIRS "."
    REQUIRES 
        wifi_station 
        nvs_flash
        esp_event
        esp_netif
        camera_service
        mqtt_service
        i2c_bus
        sht30_component
        d7_component
        esp_timer
        clock_sync
        orchestrator
        camera_service
)
