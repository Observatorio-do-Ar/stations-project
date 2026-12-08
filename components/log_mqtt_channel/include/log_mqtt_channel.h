#ifndef LOG_MQTT_CHANNEL
#define LOG_MQTT_CHANNEL

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

// ESTADO ATUAL: STUB

bool log_mqtt_channel_available(void);
esp_err_t log_mqtt_channel_send(const uint8_t *buf, size_t len); 

#endif //LOG_MQTT_CHANNEL