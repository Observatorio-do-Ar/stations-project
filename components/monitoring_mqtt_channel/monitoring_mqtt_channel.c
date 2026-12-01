#include "monitoring_mqtt_channel.h"
#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "mqtt_service.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>


static const char *tag = "monitoring_mqtt_channel";
static const char *MONITORING_TOPIC_SUFFIX = "monitoring";
static const uint8_t qos_level = CONFIG_MONITORING_MQTT_CHANNEL_QOS;
static const uint32_t wait_ack_timeout_ms = CONFIG_MONITORING_MQTT_CHANNEL_CONFIRM_TIMEOUT_MS;

_Static_assert(
    CONFIG_MONITORING_MQTT_CHANNEL_QOS >= 1,
    "monitoring_mqtt_channel exige QoS 1 ou 2"
);

/*******************************************************
* Declaração de função privada
*/
static bool make_topic(
    char* topic_out, 
    size_t topic_out_len
);

/*******************************************************
* Definição de função privada
*/
static bool make_topic(
    char* topic_out, 
    size_t topic_out_len
)
{
    int n = snprintf(
        topic_out, 
        topic_out_len, 
        "%s/%s/%s",
        CONFIG_MONITORING_MQTT_CHANNEL_TOPIC_PREFIX,
        CONFIG_MONITORING_MQTT_CHANNEL_CLIENT_ID,
        MONITORING_TOPIC_SUFFIX
    );

    if (n < 0 || (size_t)n >= topic_out_len) {
        ESP_LOGE(tag, "Make Topic: Erro na formatação do topico");
        return false;
    }

    return true;
}

/*******************************************************
* Definição de função privada
*/
monitoring_mqtt_channel_result_t  monitoring_mqtt_channel_send(const char* payload, size_t payload_len)
{
    if (payload == NULL || payload_len == 0) {
        ESP_LOGE(tag, "monitoring_send: Payload inválido");
        return MONITORING_INVALID_ARG;
    }

    char topic[100] = {0};
    bool b_topic_ok = make_topic(topic, sizeof(topic));
    if (!b_topic_ok) {
        ESP_LOGE(tag, "monitoring_send: Falha na criação de tópico");
        return MONITORING_TOPIC_ERR;
    }

    int msg_id = -1;
    esp_err_t esp_ret = mqtt_service_publish_tracked(
        topic, 
        payload, 
        payload_len, 
        qos_level, 
        false, 
        &msg_id
    );

    if (esp_ret != ESP_OK) {
        if (esp_ret == ESP_ERR_INVALID_STATE) return MONITORING_CHANNEL_UNAVAILABLE;
        
        ESP_LOGE(tag, 
            "monitoring_send: Falha no publish: %s", 
            esp_err_to_name(esp_ret)
        );
        return MONITORING_SEND_FAIL;
    }
    
    esp_ret = mqtt_service_wait_ack(msg_id, wait_ack_timeout_ms);


    switch (esp_ret) {
        case ESP_OK:
            return MONITORING_OK;

        case ESP_ERR_TIMEOUT:
            ESP_LOGW(tag, "monitoring_send: Envio sem confirmação no prazo");
            return MONITORING_NOT_CONFIRMED;

        case ESP_ERR_INVALID_STATE:
            ESP_LOGE(tag, "monitoring_send: Canal indisponível");
            return MONITORING_CHANNEL_UNAVAILABLE;

        default:
            ESP_LOGE(tag, "monitoring_send: Falha no envio: %s", esp_err_to_name(esp_ret));
            return MONITORING_SEND_FAIL;
    }
}