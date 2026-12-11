#include "esp_err.h"
#include "esp_timer.h"
#include "esp_event.h"
#include "json_log_fields.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "clock_sync.h"
#include "orchestrator.h"
#include "log_mqtt_channel.h"
#include "json_serializer.h"
#include "include/orchestrator_fsm.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "message_types.h"
#include "nvm_service.h"
#include <stddef.h>
#include <stdint.h>

#define CYCLE_INTERVAL_US ((int64_t) 2 * 60 * 1000000) 

static orchestrator_fsm_conditions_t orchestrator_current_conditions = {0};
static const size_t orchestrator_queue_size = 10;
static QueueHandle_t orchestrator_queue = NULL;

/* Os dados dessa struct devem ser copiados
*  para a variável message_data_t msg_recvd
*  dentro do handler de eventos de link para 
*  impedir condições corrida entre o event_loop
*  e task do orquestrador
*  TLDR: Condição de corrida.
*/
static struct {
    int64_t instant_link_up;
    int64_t instant_link_down;

    bool b_instant_link_up_trusted;
    bool b_instant_link_down_trusted;
    bool loss_pending;
} link_handler_internal = {0};

/* Essa struct recebe os dados copiados do msg_recvd
*  na função orchestrator_message_handler
*  a partir variável message_data_t msg_recvd
*  dentro do handler de mensagens recebidas.
*  A primeira vista são dados redundantes,
*  mas link_notify garant eque o estado leia 
*  os instantes certos ao ser tratado
*  em caso de troca na prioridade de estados.
*  TLDR: desacoplamento de prioridade de estado
*/
static struct {
    int64_t instant_link_up;
    int64_t instant_link_down;
    bool b_instant_link_up_trusted;
    bool b_instant_link_down_trusted;
} link_notify = {0};

static BaseType_t orchestrator_recv(message_data_t* msg_out, int64_t msg_timeout_us);
static void orchestrator_message_handler(message_data_t* msg_in);
static void orchestrator_state_handler(states_t current_state);

static void orchestrator_link_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

/* 
* falta definir se isso aqui vai ser necessário
*  agora que percebi que não tem MQTT_EVENTS no loop principal 
static void orchestrator_channel_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
); 
*/


static BaseType_t orchestrator_recv(message_data_t* msg_out, int64_t msg_timeout_us)
{   
    if (msg_out == NULL) { return pdFALSE; }
    
    return xQueueReceive(
        orchestrator_queue, 
        msg_out,
        pdMS_TO_TICKS((msg_timeout_us / 1000)) 
    );
}

static void orchestrator_message_handler(message_data_t* msg_in)
{
    switch (msg_in->e_msg_source) {
        case SOURCE_LINK: {
            link_notify.instant_link_up = msg_in->data.link_restablished.instant_link_up;
            link_notify.instant_link_down = msg_in->data.link_restablished.instant_link_down;
            link_notify.b_instant_link_up_trusted = msg_in->data.link_restablished.instant_link_up_trusted;
            link_notify.b_instant_link_down_trusted = msg_in->data.link_restablished.instant_link_down_trusted;
            orchestrator_current_conditions.link_restored_pending = true;
            break;
        }
        case SOURCE_COMMAND_CHANNEL:{
            orchestrator_current_conditions.command_pending =  true;
            break;
        }

    }
}

static void orchestrator_state_handler(states_t current_state)
{
    switch (current_state) {
        case LINK_NOTIFY:{
            esp_err_t esp_ret;
            js_log_t log = {0};

            log.log_code = LOG_LINK_RESTORED;
            
            /* To-Do: Fazer o preenchimento dos outros campos fora de log.data */

            if (link_notify.b_instant_link_up_trusted) {
                log.data.link_restored.instant_up = link_notify.instant_link_up;
                log.data.link_restored.up_available = true;
            } else {
                log.data.link_restored.instant_up = 0;
                log.data.link_restored.up_available = false;
            }

            if (link_notify.b_instant_link_down_trusted) {
                log.data.link_restored.instant_down = link_notify.instant_link_down;
                log.data.link_restored.down_available = true;
            } else {
                log.data.link_restored.instant_down = 0;
                log.data.link_restored.down_available = false;
            }

            char payload[JS_LOG_BUF_SIZE] = {0};
            size_t payload_written_size = 0;

            esp_ret = js_log_serialize(&log, payload, sizeof(payload), &payload_written_size);
            if (esp_ret != ESP_OK) {
                orchestrator_current_conditions.link_restored_pending = false;
                break;
            }

            bool b_log_channel_available = log_mqtt_channel_available();

            if (b_log_channel_available) {
                log_mqtt_channel_result_t send_ret = log_mqtt_channel_send(payload, payload_written_size);

                if (send_ret != LOG_OK) { nvm_save_log(payload, payload_written_size); }
            } else {
                nvm_save_log(payload, payload_written_size);
            }

            orchestrator_current_conditions.link_restored_pending = false;
            break;
        }

        case COMMAND_PROCESSING:{
            // Falta rotina
            orchestrator_current_conditions.command_pending = false;
            break;
        }

        case MONITORING_CYCLE:{
            // Falta rotina
            orchestrator_current_conditions.cycle_due = false;
            break;
        }

        case PAYLOAD_RETRANSMISSION:{
            // Falta rotina
            orchestrator_current_conditions.retransmission_possible = false;
            break;
        }

        default: break;
    }
}


void orchestrator_task(void* pv_parameters)
{
    states_t current_state = IDLE;
    int64_t monitoring_cycle_due_us = esp_timer_get_time();
    int64_t time_left_to_cycle_us = 0;
    message_data_t msg_recvd = {0};
    
    while (1) {
        if (current_state == IDLE) {
            time_left_to_cycle_us = monitoring_cycle_due_us - esp_timer_get_time();
            if (time_left_to_cycle_us <= 0) {
                time_left_to_cycle_us = 0;
                orchestrator_current_conditions.cycle_due = true;
            }

            if (orchestrator_recv(&msg_recvd, time_left_to_cycle_us)) 
            {
                orchestrator_message_handler(&msg_recvd);
            }

            current_state = orchestrator_fsm_decide_state(&orchestrator_current_conditions);
        }

        orchestrator_state_handler(current_state);

        if (current_state == MONITORING_CYCLE) {
            monitoring_cycle_due_us = esp_timer_get_time() + CYCLE_INTERVAL_US;
        }

        current_state = IDLE;
    }
}

static void orchestrator_link_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    clock_sync_s clock_data;
    switch (event_id) 
    {
        case IP_EVENT_STA_GOT_IP:{
            if (!link_handler_internal.loss_pending) { break; }


            esp_err_t esp_ret = clock_sync_get_time_ref(&(clock_data));
            if (esp_ret == ESP_OK) {
                link_handler_internal.instant_link_up = clock_data.timestamp_current;
                link_handler_internal.b_instant_link_up_trusted = clock_data.b_clock_trusted;
            } else {
                link_handler_internal.instant_link_up = -1;
                link_handler_internal.b_instant_link_up_trusted = false;
            }

            message_data_t link_data = {
                .e_msg_source = SOURCE_LINK,
                .data = {
                    .link_restablished = {
                        .instant_link_up = link_handler_internal.instant_link_up,
                        .instant_link_down = link_handler_internal.instant_link_down,
                        .instant_link_up_trusted = link_handler_internal.b_instant_link_up_trusted,
                        .instant_link_down_trusted = link_handler_internal.b_instant_link_down_trusted
                    }
                }
            };

            xQueueSend(orchestrator_queue, &link_data, 0);
            link_handler_internal.loss_pending = false;
            break;
        }

        case WIFI_EVENT_STA_DISCONNECTED:{
            esp_err_t esp_ret = clock_sync_get_time_ref(&(clock_data));
            if (esp_ret == ESP_OK) {
                link_handler_internal.instant_link_down = clock_data.timestamp_current;
                link_handler_internal.b_instant_link_down_trusted = clock_data.b_clock_trusted;
            } else {
                link_handler_internal.instant_link_down = -1;
                link_handler_internal.b_instant_link_down_trusted = false;
            }

            link_handler_internal.loss_pending = true;
            break;
        }
    }
}

/* static void orchestrator_channel_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    switch (event_id) {
        case MQTT_EVENT_CONNECTED:{
            // Falta tratamento (uma setar variável?)
            break;
        }
        case MQTT_EVENT_DISCONNECTED:{
            // Falta tratamento (uma setar variável?)
            break;
        }
    }
} */

void orchestrator_init(void)
{
    orchestrator_queue = xQueueCreate(
        orchestrator_queue_size, 
        sizeof(message_data_t)
    );
    // falta verificação

    esp_event_handler_register(
        WIFI_EVENT,
        WIFI_EVENT_STA_DISCONNECTED,
        orchestrator_link_event_handler,
        NULL
    );
    // falta verificação
    esp_event_handler_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        orchestrator_link_event_handler,
        NULL
    );
    // falta verificação
    
    /* Verificar o que fazer. O componente MQTT cria um evento loop privado
    esp_event_handler_register(
        MQTT_EVENTS, << Esse símbolo só é acessível dentro de mqtt_clients.c
        MQTT_EVENT_CONNECTED,
        orchestrator_channel_event_handler,
        NULL
    ); */

}