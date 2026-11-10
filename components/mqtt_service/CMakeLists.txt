idf_component_register(
    SRCS "mqtt_service.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES espressif__mqtt
)

target_add_binary_data(${COMPONENT_LIB} ${PROJECT_DIR}/${CONFIG_MQTT_SERVER_CA_FILE} TEXT)
