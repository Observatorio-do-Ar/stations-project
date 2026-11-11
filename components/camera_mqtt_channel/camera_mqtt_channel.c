#include "esp_err.h"
#include "camera_mqtt_channel.h"
#include "camera_service.h"
#include "esp_log.h"
#include "include/camera_mqtt_channel.h"
#include "mqtt_service.h"
#include "sdkconfig.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const char *TAG = "camera_mqtt_service";

/*******************************************************
* Declaração de função privada
*/
static bool make_topic(
    time_t timestamp, 
    char* topic_out, 
    size_t topic_out_len
);

/*******************************************************
* Definição de função privada
*/
static bool make_topic(
    time_t timestamp, 
    char* topic_out, 
    size_t topic_out_len
)
{
    int n = snprintf(
        topic_out, 
        topic_out_len, 
        "%s/%s/camera/%lld",
        CONFIG_CAMERA_MQTT_CHANNEL_TOPIC_PREFIX,
        CONFIG_MQTT_CLIENT_ID,
        (long long)timestamp
    );

    if (n < 0 || (size_t)n >= topic_out_len) {
        ESP_LOGE(TAG, "Make Topic: Erro na formatação do topico");
        return false;
    }

    return true;
}

/*******************************************************
* Definição de função publica
*/
camera_mqtt_channel_result_t camera_mqtt_channel_send(time_t timestamp, bool cicle_valid)
{   
    esp_err_t esp_ret;

    bool b_camera_init = camera_service_is_init();
    if (!b_camera_init) {
        ESP_LOGE(TAG, "send: A camera não foi iniciado");
        return IMG_INVALID_STATE;
    }
    
    camera_service_frame_t* camera_service_frame = NULL;
    const uint8_t* camera_pix_frame = NULL;
    size_t camera_pix_len;
    
    #if CONFIG_CAMERA_MQTT_CHANNEL_FRAME_PROPERTIES
        size_t camera_pix_width;
        size_t camera_pix_length;
        frame_pixformat_t camera_pix_format;
    #endif // CONFIG_CAMERA_MQTT_CHANNEL_FRAME_PROPERTIES

    esp_ret = camera_service_capture(&camera_service_frame);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao capturar imagem");
        return IMG_CAPTURE_FAIL;
    }

    camera_pix_frame = camera_service_frame_data(camera_service_frame);
    if (!camera_pix_frame){
        ESP_LOGE(TAG, "Send: Quadro de pixels inválido");
        return IMG_CAPTURE_FAIL;
    }
    ESP_LOGI(TAG, "send: ponteiro para quadro de pixel recebido !");

    camera_pix_len = camera_service_frame_len(camera_service_frame);
    ESP_LOGI(TAG, "Bytes ocupados pelo pixel: %lu", camera_pix_len);

    #if CONFIG_CAMERA_MQTT_CHANNEL_FRAME_PROPERTIES
        camera_pix_format = camera_service_frame_format(camera_service_frame);
        ESP_LOGI(TAG, "Send: Formato de pixel: %d", camera_pix_format);

        camera_pix_width = camera_service_frame_width(camera_service_frame);
        ESP_LOGI(TAG, "Largura de pixel: %lu", camera_pix_width);

        camera_pix_length = camera_service_frame_length(camera_service_frame);
        ESP_LOGI(TAG, "Comprimento de pixel: %lu", camera_pix_length);
    #endif // CAMERA_MQTT_CHANNEL_FRAME_PROPERTIES

    if (!cicle_valid) {
        ESP_LOGW(TAG, "Send: Ciclo invalido, descartando imagem...");
        esp_ret = camera_service_frame_release(camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Send: alha ao liberar o buffer");
            abort();
        }
        return IMG_DISCARDED;
    }

    bool b_mqtt_connected = mqtt_service_is_connected();
    mqtt_service_connection_state_t mqtt_state = mqtt_service_get_state();

    if (!b_mqtt_connected || mqtt_state != MQTT_SERVICE_STATE_CONNECTED) {
        ESP_LOGE(TAG, "Send: Canal de transporte indisponivel");
        esp_ret = camera_service_frame_release(camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Send: Falha ao liberar o buffer");
            abort();
        }
        return IMG_CHANNEL_UNAVAILABLE;
    }

    char topic[100];
    bool b_topic_ok = make_topic(timestamp, topic, sizeof(topic));
    
    if (!b_topic_ok) {
        esp_ret = camera_service_frame_release(camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Send: Falha ao liberar o buffer");
            abort();
        }
        return IMG_TOPIC_ERR;
    }
    
    ESP_LOGI(TAG, "Topico: %s", topic);

    esp_ret = mqtt_service_publish(topic, camera_pix_frame, camera_pix_len, 1, 0);
   
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Send: Falha na transmissão de imagem");
        esp_ret = camera_service_frame_release(camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Send: Falha ao liberar o buffer");
            abort();
        }
        return IMG_SEND_FAIL;
    } else {
        esp_ret = camera_service_frame_release(camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Send: Falha ao liberar o buffer");
            abort();
        }
        return IMG_OK;
    }
}