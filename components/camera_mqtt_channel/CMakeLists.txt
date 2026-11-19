idf_component_register(
    SRCS "camera_mqtt_channel.c"
    INCLUDE_DIRS "include"
    REQUIRES 
        camera_service
        mqtt_service
)
