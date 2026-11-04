#ifndef MQTT_SERVICE_H
#define MQTT_SERVICE_H
#include "esp_err.h"
#include "mqtt_client.h"

esp_err_t mqtt_service_init(esp_mqtt_client_handle_t *client_out);
esp_mqtt_client_connection_state_t mqtt_service_get_state(const esp_mqtt_client_handle_t client_out);

#endif // MQTT_SERVICE_H
