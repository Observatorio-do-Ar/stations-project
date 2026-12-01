#ifndef MQTT_SERVICE_H
#define MQTT_SERVICE_H
#include "esp_err.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef enum mqtt_service_connection_state_t{
    MQTT_SERVICE_STATE_NOT_INITIALIZED = 0,  /*!< MQTT Client is not initialized */
    MQTT_SERVICE_STATE_NOT_STARTED,          /*!< MQTT Client is initialized, but not started */
    MQTT_SERVICE_STATE_DISCONNECTED,         /*!< MQTT Client is started, but not connected to the broker */
    MQTT_SERVICE_STATE_CONNECTED,            /*!< MQTT Client is connected to the broker */
    MQTT_SERVICE_STATE_WAITING_RECONNECT,    /*!< MQTT Client is waiting for reconnection request */
    MQTT_SERVICE_STATE_UNDEFINED
} mqtt_service_connection_state_t;

esp_err_t mqtt_service_init(void);
esp_err_t mqtt_service_wait_connected(uint32_t timeout);
bool mqtt_service_is_connected(void);
mqtt_service_connection_state_t mqtt_service_get_state(void);

esp_err_t mqtt_service_publish(
    const char* topic,
    const void* data,
    size_t data_len,
    uint8_t data_qos,
    bool data_retain
);

esp_err_t mqtt_service_publish_tracked(
    const char* topic,
    const void* data,
    size_t data_len,
    uint8_t data_qos,
    bool data_retain,
    int* ret_msg_id
);

esp_err_t mqtt_service_wait_ack(
    int msg_id, 
    uint32_t timeout_ms
);

/* To-do: Definir quando precisar de envio não bloqueante
 esp_err_t mqtt_service_enqueue(
    const char* topic,
    const void* data,
    size_t data_len,
    uint8_t data_qos,
    bool data_retain
);
 */
#endif // MQTT_SERVICE_H
