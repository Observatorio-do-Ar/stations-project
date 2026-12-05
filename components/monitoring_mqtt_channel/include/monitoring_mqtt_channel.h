#ifndef MONITORING_MQTT_CHANNEL_H
#define MONITORING_MQTT_CHANNEL_H

#include <stddef.h>

typedef enum monitoring_mqtt_channel_result_t{
    MONITORING_OK = 0,
    MONITORING_INVALID_ARG,
    MONITORING_CHANNEL_UNAVAILABLE,
    MONITORING_TOPIC_ERR,
    MONITORING_NOT_CONFIRMED,
    MONITORING_SEND_FAIL
} monitoring_mqtt_channel_result_t;

monitoring_mqtt_channel_result_t monitoring_mqtt_channel_send(const char* payload, size_t payload_len);

#endif //MONITORING_MQTT_CHANNEL_H