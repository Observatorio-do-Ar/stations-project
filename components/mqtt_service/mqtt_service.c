#include "mqtt_service.h"
#include "esp_err.h"
#include "esp_event_base.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "mqtt_client.h"
#include "sdkconfig.h"
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MQTT_CONNECTED_BIT BIT0
#define MQTT_SUBSCRIBED_BIT BIT1

static const char *TAG = "mqtt_service";

extern const uint8_t server_cert_crt_start[] asm("_binary_ca_respira_crt_start");
extern const uint8_t server_cert_crt_end[] asm("_binary_ca_respira_crt_end");

_Static_assert(
    pdMS_TO_TICKS(CONFIG_MQTT_SERVICE_ACK_POLL_MS) >= 1, 
    "O valor de polling convertido em ticks deve ser maior que 1"
);

#ifdef CONFIG_MQTT_SERVICE_ACK_RING_LIST_LEN
    enum { ACK_RING_LIST_LEN = CONFIG_MQTT_SERVICE_ACK_RING_LIST_LEN };
#else
    enum { ACK_RING_LIST_LEN = 16 }; 
#endif

enum { ACK_POLL_MS = CONFIG_MQTT_SERVICE_ACK_POLL_MS };
static int ack_ring_list[ACK_RING_LIST_LEN] = {0};
static size_t ack_ring_list_head = 0;
static portMUX_TYPE ack_ring_spinlock = portMUX_INITIALIZER_UNLOCKED;

static esp_mqtt_client_handle_t mqtt_client = NULL;
static EventGroupHandle_t mqtt_events;

/***********************************************
* Protótipos de funções privadas
*/
static void on_mqtt_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

static esp_err_t publish_internal(
    const char* topic,
    const void* data,
    size_t data_len,
    uint8_t data_qos,
    bool data_retain,
    int* ret_msg_id
);

static void ack_ring_push(int msg_id);
static bool ack_ring_take(int msg_id);

static mqtt_service_connection_state_t enum_from_mqtt_lib();

/***********************************************
* Definição de funções privadas
*/
static void on_mqtt_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    ESP_LOGI(
        TAG,
        "Evento recebido do loop: base (%s), id de evento (%" PRIi32 ")",
        event_base,
        event_id
    );

    esp_mqtt_event_handle_t mqtt_event_data = (esp_mqtt_event_handle_t) event_data;
    esp_mqtt_client_handle_t mqtt_event_client = mqtt_event_data->client;
    esp_mqtt_event_id_t mqtt_event_id = (esp_mqtt_event_id_t) event_id;
    
    switch (mqtt_event_id) {
        case MQTT_EVENT_CONNECTED:
            if (!mqtt_client || !mqtt_event_client) {
                ESP_LOGE(TAG, "Evento Conectado: Cliente MQTT nulo");
                break;
            }
            xEventGroupSetBits(mqtt_events, MQTT_CONNECTED_BIT);
            ESP_LOGI(TAG, "Evento Conectado: Cliente MQTT conectado!");
            break;

        case MQTT_EVENT_DISCONNECTED:
            xEventGroupClearBits(mqtt_events, MQTT_CONNECTED_BIT);
            xEventGroupClearBits(mqtt_events, MQTT_SUBSCRIBED_BIT);
            ESP_LOGI(TAG, "Evento Disconnected: Cliente MQTT desconectado!");
            break;
        
        case MQTT_EVENT_SUBSCRIBED: {
            esp_mqtt_error_type_t err = mqtt_event_data->error_handle->error_type;
            if (err == MQTT_ERROR_TYPE_SUBSCRIBE_FAILED) {
                ESP_LOGE(TAG, "Evento Subscribed: Falha ao assinar topico!");
                break;
            }

            xEventGroupSetBits(mqtt_events, MQTT_SUBSCRIBED_BIT);

            if (mqtt_event_data->data != NULL && mqtt_event_data->data_len > 0) {
                uint8_t initial_byte = (uint8_t) mqtt_event_data->data[0];
                ESP_LOGI(
                    TAG, 
                    "Evento Subscribed: msg_id (%d), retorno (0x%02x)",
                    mqtt_event_data->msg_id,
                    initial_byte
                );
            }
            break;
        }
        case MQTT_EVENT_UNSUBSCRIBED:
            xEventGroupClearBits(mqtt_events, MQTT_SUBSCRIBED_BIT);
            ESP_LOGI(
                TAG, 
                "Evento Unsubscribed: msg_id (%d)",
                mqtt_event_data->msg_id
            );
            break;
        
        case MQTT_EVENT_PUBLISHED:
            ack_ring_push(mqtt_event_data->msg_id);
            ESP_LOGI(
                TAG, 
                "Evento Published: msg_id (%d)",
                mqtt_event_data->msg_id
            );
            break;
        
        case MQTT_EVENT_DATA:
            ESP_LOGI(TAG, "Evento Event_Data: Mensagem recebida");
            
            if (mqtt_event_data->current_data_offset == 0) {
                printf(
                    "Topico: %.*s\r\n",
                    mqtt_event_data->topic_len,
                    mqtt_event_data->topic
                );
            }

            printf(
                "Dado [%d/%d]: %.*s\r\n",
                mqtt_event_data->current_data_offset + mqtt_event_data->data_len,
                mqtt_event_data->total_data_len,
                mqtt_event_data->data_len,
                mqtt_event_data->data
            );
            break;
        
        case MQTT_EVENT_ERROR:{
            esp_mqtt_error_type_t error = mqtt_event_data->error_handle->error_type;
            switch (error) {
                case MQTT_ERROR_TYPE_NONE:
                    ESP_LOGE(TAG, "Evento Error: Erro desconhecido");
                    break;

                case MQTT_ERROR_TYPE_TCP_TRANSPORT:
                    ESP_LOGE(
                        TAG, "Evento Error: Ultimo erro reportado por esp-tls: 0x%x",
                        mqtt_event_data->error_handle->esp_tls_last_esp_err
                    );

                    ESP_LOGE(
                        TAG, "Evento Error: Ultimo erro da pilha TLS: 0x%x",
                        mqtt_event_data->error_handle->esp_tls_stack_err
                    );

                    ESP_LOGE(
                        TAG, "Evento Error: Verificação de certificado: 0x%x",
                        mqtt_event_data->error_handle->esp_tls_cert_verify_flags
                    );
                    break;

                case MQTT_ERROR_TYPE_CONNECTION_REFUSED:
                    ESP_LOGE(
                        TAG, "Evento Error: Conexão recusada - erro (0x%x)", 
                        mqtt_event_data->error_handle->connect_return_code
                    );
                    break;

                case MQTT_ERROR_TYPE_SUBSCRIBE_FAILED:
                    ESP_LOGE(TAG, "Evento Error: Falha ao se inscrever");
                    break;
            }
            break;
        }

        case MQTT_EVENT_BEFORE_CONNECT: break;
        case MQTT_EVENT_ANY: break;
        case MQTT_EVENT_DELETED: break;
        case MQTT_USER_EVENT: break;
    }
    return;
}

static esp_err_t publish_internal(
    const char* topic,
    const void* data,
    size_t data_len,
    uint8_t data_qos,
    bool data_retain,
    int* ret_msg_id
)
{
    if (data_len == 0 || data_len > INT_MAX) {
        ESP_LOGE(TAG, "Publish: Tamanho invalido de payload");
        return ESP_ERR_INVALID_ARG;
    }

    if (topic == NULL || data == NULL || data_qos >2) {
        return ESP_ERR_INVALID_ARG;
    }
    
    bool b_connected = mqtt_service_is_connected();
    if (!mqtt_client || !b_connected) {
        ESP_LOGE(TAG, "Publish: Cliente MQTT não iniciado ou desconectado");
        return ESP_ERR_INVALID_STATE;
    }
    
    int msg_id;
    msg_id = esp_mqtt_client_publish(
        mqtt_client,
        topic, 
        (const char *) data, 
        data_len,
        data_qos,
        data_retain
    );

    if (msg_id >=0) {
        if (ret_msg_id != NULL) {
            *ret_msg_id = msg_id;
        }
        return ESP_OK;
    } else if (msg_id == -2) {
        return ESP_ERR_NO_MEM;
    } else {
        return ESP_FAIL;
    }
}

static void ack_ring_push(int msg_id)
{
    portENTER_CRITICAL(&ack_ring_spinlock);
        ack_ring_list[ack_ring_list_head] = msg_id;
        ack_ring_list_head = (ack_ring_list_head + 1) % ACK_RING_LIST_LEN;
    portEXIT_CRITICAL(&ack_ring_spinlock);
}

static bool ack_ring_take(int msg_id)
{
    if (msg_id <= 0) return false;
    
    bool b_take = false;

    portENTER_CRITICAL(&ack_ring_spinlock);
        for (int idx = 0; idx < ACK_RING_LIST_LEN; idx++) {
            if (ack_ring_list[idx] == msg_id) {
                b_take = true;
                ack_ring_list[idx] = 0;
                break;
            }
        }
    portEXIT_CRITICAL(&ack_ring_spinlock);
    return b_take;
}

static mqtt_service_connection_state_t enum_from_mqtt_lib(void)
{
    esp_mqtt_client_connection_state_t mqtt_state = esp_mqtt_client_get_state(mqtt_client);

    switch (mqtt_state) {
        case MQTT_CLIENT_STATE_NOT_INITIALIZED: return MQTT_SERVICE_STATE_NOT_INITIALIZED;
        case MQTT_CLIENT_STATE_NOT_STARTED: return MQTT_SERVICE_STATE_NOT_STARTED;
        case MQTT_CLIENT_STATE_DISCONNECTED: return MQTT_SERVICE_STATE_DISCONNECTED;
        case MQTT_CLIENT_STATE_CONNECTED: return MQTT_SERVICE_STATE_CONNECTED;
        case MQTT_CLIENT_STATE_WAITING_RECONNECT: return MQTT_SERVICE_STATE_WAITING_RECONNECT;
        default: return MQTT_SERVICE_STATE_UNDEFINED;
    }
    return MQTT_SERVICE_STATE_UNDEFINED;
}

/***********************************************
* Definição de funções publicas
*/
esp_err_t mqtt_service_init(void){

    esp_err_t esp_ret;

    mqtt_events = xEventGroupCreate();
    if (!mqtt_events) {
        return ESP_ERR_NO_MEM;
    }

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
    
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!mqtt_client) {
        ESP_LOGE(TAG, "Init: Falha ao criar cliente");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Init: Cliente configurado");

    esp_ret = esp_mqtt_client_register_event(
        mqtt_client,
        ESP_EVENT_ANY_ID, 
        &on_mqtt_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Init: Falha ao registrar operador de eventos");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Init: Operador de eventos registrado");


    esp_ret = esp_mqtt_client_start(mqtt_client); 
    if (esp_ret == ESP_ERR_INVALID_ARG) {
        ESP_LOGE(TAG, "Init: Cliente não foi iniciado");
        return ESP_ERR_INVALID_ARG;
    } else if (esp_ret == ESP_FAIL) {
        ESP_LOGE(TAG, "Init: Falha ao iniciar cliente MQTT");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Init: resultado da inicialização: %d", esp_ret);

    return ESP_OK;
}

bool mqtt_service_is_connected(void)
{
    if (!mqtt_events){
        ESP_LOGE(TAG, "mqtt_is_connected: grupo de eventos não foi iniciado");
        return false;
    }

    return ((xEventGroupGetBits(mqtt_events) & MQTT_CONNECTED_BIT) != 0);
}

esp_err_t mqtt_service_wait_connected(uint32_t timeout_ms)
{
    if (mqtt_events == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    EventBits_t bits = xEventGroupWaitBits(
        mqtt_events, 
        MQTT_CONNECTED_BIT, 
        pdFALSE, 
        pdTRUE, 
        pdMS_TO_TICKS(timeout_ms)
    );

    return (bits & MQTT_CONNECTED_BIT) ? ESP_OK : ESP_ERR_TIMEOUT;
}

mqtt_service_connection_state_t mqtt_service_get_state(void)
{
    return enum_from_mqtt_lib();
}

esp_err_t mqtt_service_publish(
    const char *topic, 
    const void *data, 
    size_t data_len, 
    uint8_t data_qos, 
    bool data_retain
)
{
    return publish_internal(topic, data, data_len, data_qos, data_retain, NULL);
}

esp_err_t mqtt_service_publish_tracked(
    const char* topic,
    const void* data,
    size_t data_len,
    uint8_t data_qos,
    bool data_retain,
    int* ret_msg_id
)
{   
    if (ret_msg_id == NULL) { return ESP_ERR_INVALID_ARG; }
    *ret_msg_id = -1;
    if (data_qos == 0)      { return ESP_ERR_INVALID_ARG; }

    return publish_internal(topic, data, data_len, data_qos, data_retain, ret_msg_id);
}

esp_err_t mqtt_service_wait_ack(
    int msg_id, 
    uint32_t timeout_ms
)
{
    if (msg_id <= 0) {
        return ESP_ERR_INVALID_ARG;
    }

    bool b_ack;

    TickType_t start = xTaskGetTickCount();
    TickType_t timeout_ticks = pdMS_TO_TICKS(timeout_ms);
    TickType_t poll_ticks = pdMS_TO_TICKS(ACK_POLL_MS);
    TickType_t elapsed;
    TickType_t remaining;

    while (true) {
        b_ack = ack_ring_take(msg_id);
        if (b_ack) return ESP_OK;

        if (!mqtt_service_is_connected()) return ESP_ERR_INVALID_STATE;

        elapsed = xTaskGetTickCount() - start;
        if (elapsed >= timeout_ticks) break;

        remaining = timeout_ticks - elapsed;
        vTaskDelay(remaining < poll_ticks ? remaining : poll_ticks);
    }

    return ESP_ERR_TIMEOUT;
}