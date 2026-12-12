#ifndef LOG_MQTT_CHANNEL
#define LOG_MQTT_CHANNEL

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

// ESTADO ATUAL: STUB

typedef enum log_mqtt_channel_result_t{
   LOG_OK = 0,
   LOG_INVALID_ARG,
   LOG_CHANNEL_UNAVAILABLE,
   LOG_TOPIC_ERR,
   LOG_NOT_CONFIRMED,
   LOG_SEND_FAIL
} log_mqtt_channel_result_t;


bool log_mqtt_channel_available(void);
log_mqtt_channel_result_t log_mqtt_channel_send(const char *buf, size_t len); 

#endif //LOG_MQTT_CHANNEL