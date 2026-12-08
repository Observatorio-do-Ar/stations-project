#include "log_mqtt_channel.h"

bool g_force_error = false; //variável para teste de ramos condicionais

bool log_mqtt_channel_available(void)
{
    return true;
}


esp_err_t log_mqtt_channel_send(const uint8_t *buf, size_t len)
{
    (void)buf; (void)len;
    return g_force_error ? ESP_FAIL : ESP_OK;
}