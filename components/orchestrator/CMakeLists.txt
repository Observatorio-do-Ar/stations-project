idf_component_register(
    SRCS "orchestrator.c"
    INCLUDE_DIRS "include"
    REQUIRES 
        commands_mqtt_channel
        monitoring_mqtt_channel
        nvm_service
        esp_timer
)
