#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "sht30_component.h"
#include "sht30_mqtt_channel.h"
#include "mqtt_service.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"

static const char *tag = "sht30_mqtt_channel";
static const uint8_t qos_level = CONFIG_SHT30_MQTT_CHANNEL_QOS;

/*******************************************************
* Declaração de função privada
*/
static bool make_topic(
    char* topic_out, 
    size_t topic_out_len
);

static bool make_payload(
    sht30_data_t* data,
    cJSON** out_payload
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
        "%s/%s/sht30",
        CONFIG_CAMERA_MQTT_CHANNEL_TOPIC_PREFIX,
        CONFIG_CAMERA_MQTT_CHANNEL_CLIENT_ID
    );

    if (n < 0 || (size_t)n >= topic_out_len) {
        ESP_LOGE(tag, "Make Topic: Erro na formatação do topico");
        return false;
    }

    return true;
}

static bool make_payload(
    sht30_data_t* data, 
    cJSON** out_payload
)
{
    if (out_payload == NULL) {
        ESP_LOGE(tag, "Make_Payload: Argumento inválido");
        return false;
    }

    (*out_payload) = cJSON_CreateObject();
    if ((*out_payload) == NULL) {
        ESP_LOGE(tag, "Make_Payload: Objeto não foi criado");
        return false;
    }
    
    float temp = (*data).sht30_temp;
    cJSON *temp_str = cJSON_AddNumberToObject((*out_payload), "temp", temp);
    if (temp_str == NULL) {
        ESP_LOGE(tag, "Make_Payload: Falha a adicionar temperatura");
        return false;
    }

    float hum = (*data).sht30_hum;
    cJSON *hum_str = cJSON_AddNumberToObject((*out_payload), "hum", hum);
    if (hum_str == NULL) {
        ESP_LOGE(tag, "Make_Payload: Falha a adicionar umidade");
        return false;
    }

    cJSON_Print((*out_payload));
    return true;
}

/*******************************************************
* Definição de função privada
*/
sht30_mqtt_channel_result_t sht30_mqtt_channel_send(time_t timestamp, bool cicle_valid, sht30_data_t* data)
{
    if (!cicle_valid) {
        ESP_LOGW(tag, "sht30_send: Ciclo invalido");
        return SHT30_DISCARDED;
    }

    esp_err_t esp_ret;
    
    esp_ret = sht30_probe();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "sht30_send: SHT30 não conectado");
        return SHT30_NOT_CONNECTED;
    }

    char topic[100] = {0};
    bool b_topic_ok = make_topic(topic, sizeof(topic));
    if (!b_topic_ok) {
        ESP_LOGE(tag, "sht30_send: Falha na criação de tópico");
    }

    cJSON* payload_node = NULL;
    bool b_payload_node_made = make_payload(data, &payload_node);
    if (!b_payload_node_made || payload_node == NULL) {
        ESP_LOGE(tag, "sht30_send: Falha na criação do payload");
        return SHT30_PAYLOAD_ERR;
    }

    char *payload_json = cJSON_PrintUnformatted(payload_node);

    bool b_mqtt_is_connected = mqtt_service_is_connected();
    if (!b_mqtt_is_connected) {
        ESP_LOGE(tag, "Canal indisponíivel");
        return SHT30_CHANNEL_UNAVAILABLE;
    }
    
    esp_ret = mqtt_service_publish(topic, 
        payload_json, 
        strlen(payload_json), 
        qos_level, 
        0
    );
}