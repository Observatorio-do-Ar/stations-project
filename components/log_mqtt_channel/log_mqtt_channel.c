#include "log_mqtt_channel.h"

bool g_force_error = false; //variável para teste de ramos condicionais

bool log_mqtt_channel_available(void)
{
    return true;
}


log_mqtt_channel_result_t log_mqtt_channel_send(const char *buf, size_t len)
{
    (void)buf; (void)len;
    return g_force_error ? ESP_FAIL : ESP_OK;
}