#include "mqtt_service.h"
#include "esp_err.h"

#include "esp_event_base.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "sdkconfig.h"
#include <stdint.h>
#include <string.h>

static const char *TAG = "mqtt_service";
extern const uint8_t server_cert_crt_start[] asm("_binary_ca_respira_crt_start");
extern const uint8_t server_cert_crt_end[] asm("_binary_ca_respira_crt_end");

/***********************************************
* Protótipos de funções privadas
*/
static void on_mqtt_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

/***********************************************
* Protótipos de funções privadas
*/
static void on_mqtt_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    return;
}

/***********************************************
* Definição de funções publicas
*/

esp_err_t mqtt_service_init(esp_mqtt_client_handle_t *client_out){

    esp_err_t esp_ret;

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = CONFIG_MQTT_BROKER_URI,
            .verification.certificate = (const char*)server_cert_crt_start
        },

        .credentials = {
            .username = CONFIG_MQTT_USERNAME,
            .client_id = CONFIG_MQTT_CLIENT_ID,
            .authentication.password = CONFIG_MQTT_USERNAME_PASSWORD
        }
    };
    
    *client_out = esp_mqtt_client_init(&mqtt_cfg);
    if (!(*client_out)) {
        ESP_LOGE(TAG, "Init: Falha ao criar cliente");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Init: Cliente configurado");
    vTaskDelay(1000 / portTICK_PERIOD_MS);

    esp_ret = esp_mqtt_client_register_event(
        *client_out,
        ESP_EVENT_ANY_ID, 
        &on_mqtt_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Init: Falha ao registrar operador de eventos");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Init: Operador de eventos registrado");


    esp_ret = esp_mqtt_client_start(*client_out); 
    if (esp_ret == ESP_ERR_INVALID_ARG) {
        ESP_LOGE(TAG, "Init: Argumentos invalidos iniciar cliente MQTT");
        return ESP_FAIL;
    } else if (esp_ret == ESP_FAIL) {
        ESP_LOGE(TAG, "Init: Falha ao iniciar cliente MQTT");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Init: resultado da inicialização: %d", esp_ret);

    return ESP_OK;
};

esp_mqtt_client_connection_state_t mqtt_service_get_state(const esp_mqtt_client_handle_t client_out)
{
    return esp_mqtt_client_get_state(client_out);
}