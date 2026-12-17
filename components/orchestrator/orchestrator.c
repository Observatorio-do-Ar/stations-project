#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_event.h"
#include "json_log_fields.h"
#include "json_monitoring_fields.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "clock_sync.h"
#include "orchestrator.h"
#include "log_mqtt_channel.h"
#include "monitoring_mqtt_channel.h"
#include "camera_mqtt_channel.h"
#include "json_serializer.h"
#include "d7_component.h"
#include "sdkconfig.h"
#include "sht30_component.h"
#include "orchestrator_fsm.h"
#include "camera_service.h"
#include "wifi_station.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "message_types.h"
#include "storage_service.h"
#include <stddef.h>
#include <stdint.h>

#define CYCLE_INTERVAL_US ((int64_t) 2 * 60 * 1000000) 

static const char *tag = "orchestrator";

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
static void orchestrator_cycle_run(void);
static void orchestrator_destine_critical_failure_log(int64_t timestamp, bool trusted);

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
            
            int rssi; bool rssi_present = false;
            esp_ret = wifi_sta_get_rssi(&rssi);
            if (esp_ret == ESP_OK) { rssi_present = true ;}
            
            js_log_t log = {0};
            log.log_code = LOG_LINK_RESTORED;
            log.fw_version = CONFIG_APP_PROJECT_VER;
            log.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
            log.rssi_present = rssi_present;
            log.rssi_dbm = (int16_t) rssi;
            wifi_sta_get_mac(log.mac);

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

                if (send_ret != LOG_OK) { storage_service_save_log(payload, payload_written_size); }
            } else {
                storage_service_save_log(payload, payload_written_size);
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
            orchestrator_cycle_run();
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

static void orchestrator_cycle_run(void)
{
    ESP_LOGI(tag, "******** CICLO DE MONITORAMENTO INICIADO ********");

    clock_sync_s cycle_clock_ref = {0};
    bool b_pm_sensor_read = false;
    bool b_temp_rh_sensor_read = false;

    esp_err_t esp_ret = clock_sync_get_time_ref(&cycle_clock_ref);
    if (esp_ret != ESP_OK) {
        cycle_clock_ref.b_clock_trusted = false;
        cycle_clock_ref.timestamp_current = 0;
        cycle_clock_ref.timestamp_last_synced = 0;
    }


    js_pm_t pm = {0};
    pm_d7_data_t pm_data = {0};
    esp_ret = pm_d7_read(&pm_data, 500); /* timeout provisório */
    if (esp_ret == ESP_OK) {
        pm.present = true;
        pm.pm1_0_cf1 = pm_data.pm1_0_cf1;
        pm.pm2_5_cf1 = pm_data.pm2_5_cf1;
        pm.pm10_cf1 = pm_data.pm10_cf1;
        pm.pm1_0_amb = pm_data.pm1_0_amb;
        pm.pm2_5_amb = pm_data.pm2_5_amb;
        pm.pm10_amb = pm_data.pm10_amb;
        pm.cnt_0_3um = pm_data.cnt_0_3um;
        pm.cnt_0_5um = pm_data.cnt_0_5um;
        pm.cnt_1_0um = pm_data.cnt_1_0um;
        pm.cnt_2_5um = pm_data.cnt_2_5um;
        pm.cnt_5_0um = pm_data.cnt_5_0um;
        pm.cnt_10um = pm_data.cnt_10um;
        pm.version = pm_data.version;
        pm.error_code = pm_data.error_code;
        b_pm_sensor_read = true;
    }

    js_sht30_t sht30 = {0};
    sht30_data_t sht30_data = {0};
    esp_ret = sht30_read(&sht30_data);
    if (esp_ret == ESP_OK) {
        sht30.present = true;
        sht30.humidity_pct = sht30_data.sht30_hum;
        sht30.temperature_c = sht30_data.sht30_temp;
        b_temp_rh_sensor_read = true;
    }
    
    /* 
    * Não vai existir payload de monitoramento se 
    * não tiver pelo menos um dado de sensor.
    * Cria-se um payload de registro de falha crítica, destina-o
    * e encerra o ciclo.
    */
    bool b_all_sensors_failed = !b_pm_sensor_read && !b_temp_rh_sensor_read;

    if (b_all_sensors_failed) {
        orchestrator_destine_critical_failure_log(
            cycle_clock_ref.timestamp_current, 
            cycle_clock_ref.b_clock_trusted
        );
        return;
    }


    /* Configurações da câmera para o payload*/
    js_camera_t cam = {0};
    camera_service_state_t camera_state = camera_service_get_state();
    switch (camera_state) {
        case CAMERA_SERVICE_OK:
            cam.state = JS_CAMERA_OK;
            camera_service_get_config(&cam.width, &cam.height, &cam.jpeg_quality);
            break;
        case CAMERA_SERVICE_ERROR:
            cam.state = JS_CAMERA_ERROR;   // width/height/jpeg ficam 0 -> serializador renderiza null (C27)
            break;
        default:
            cam.state = JS_CAMERA_ABSENT;
            break;
    }

    /* Informações da memória do dispositivo */
    js_heap_t internal = {
        .total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL),
        .free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        .min_free = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
        .largest_free_block = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)
    };

    js_heap_t spiram = {
        .total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM),
        .free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
        .min_free = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM),
        .largest_free_block = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)
    };

    /* Informações do vínculo */
    int rssi; bool rssi_present = false;

    esp_ret = wifi_sta_get_rssi(&rssi);
    if (esp_ret == ESP_OK) { rssi_present = true ;}

    js_monitoring_t monitoring = {
        .timestamp_s = cycle_clock_ref.timestamp_current,
        .fw_version = CONFIG_APP_PROJECT_VER,
        .sht30 = sht30,
        .pm = pm,
        .internal = internal,
        .spiram = spiram,
        .uptime_s = (uint32_t)(esp_timer_get_time() / 1000000),
        .rssi_present = rssi_present,
        .rssi_dbm = (int16_t) rssi,
        .camera = cam
    };
    wifi_sta_get_mac(monitoring.mac);

    char payload[JS_MONITORING_BUF_SIZE] = {0};
    size_t payload_written_size = 0;

    esp_ret = js_monitoring_serialize(&monitoring, payload, sizeof(payload), &payload_written_size);
    if (esp_ret != ESP_OK) { return; }

    if (cycle_clock_ref.b_clock_trusted) {
        monitoring_mqtt_channel_result_t send_ret = monitoring_mqtt_channel_send(payload, payload_written_size);
        if (send_ret != MONITORING_OK) {
            storage_service_save_measuring(payload, payload_written_size);
        }
    }

    /* 
    * Inicia fase de captura de imagem e 
    * transmissão se houver câmera.
    */
    if (camera_state == CAMERA_SERVICE_ABSENT || camera_state == CAMERA_SERVICE_ERROR) {
        return;
    }

    camera_mqtt_channel_result_t send_ret = camera_mqtt_channel_send(
        cycle_clock_ref.timestamp_current, 
        cycle_clock_ref.b_clock_trusted
    );
    
    if (send_ret == IMG_CAPTURE_FAIL || send_ret == IMG_CAPTURE_INVALID || send_ret == IMG_SEND_FAIL) {
        orchestrator_destine_critical_failure_log(
            cycle_clock_ref.timestamp_current, 
            cycle_clock_ref.b_clock_trusted
        );
    }
}

static void orchestrator_destine_critical_failure_log(int64_t timestamp, bool trusted)
{
    esp_err_t esp_ret;

    int rssi; bool rssi_present = false;
    esp_ret = wifi_sta_get_rssi(&rssi);
    if (esp_ret == ESP_OK) { rssi_present = true ;}

    js_log_t cycle_fail_log = {0};
    cycle_fail_log.data.cycle_critical_failure.timestamp_s = timestamp;
    cycle_fail_log.log_code = LOG_CYCLE_CRITICAL_FAILURE;
    cycle_fail_log.fw_version = CONFIG_APP_PROJECT_VER;
    cycle_fail_log.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    cycle_fail_log.rssi_present = rssi_present;
    cycle_fail_log.rssi_dbm =(int16_t) rssi;
    wifi_sta_get_mac(cycle_fail_log.mac);



    char payload[JS_LOG_BUF_SIZE] = {0};
    size_t payload_written_size = 0;

    esp_ret = js_log_serialize(
        &cycle_fail_log, 
        payload, 
        sizeof(payload), 
        &payload_written_size
    );
    
    if (esp_ret != ESP_OK) { return; }

    if (!trusted) { return; } /* Monta o registro, mas não envia */

    bool b_log_channel_available = log_mqtt_channel_available();
    if (b_log_channel_available) {
        log_mqtt_channel_result_t send_ret = log_mqtt_channel_send(payload, payload_written_size);
        if (send_ret != LOG_OK) { storage_service_save_log(payload, payload_written_size); }
        return;
    } else {
        storage_service_save_log(payload, payload_written_size);
        return;
    }
}

void orchestrator_task(void* pv_parameters)
{
    ESP_LOGI(tag, "******** TASK INICIADA ********");
    states_t current_state = IDLE;
    int64_t monitoring_cycle_due_us = (int64_t) CONFIG_ORCHESTRATOR_FIRST_CYCLE_DELAY_MS * 1000;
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

esp_err_t orchestrator_init(void)
{
    orchestrator_queue = xQueueCreate(
        orchestrator_queue_size, 
        sizeof(message_data_t)
    );
    if (orchestrator_queue == NULL) {
        ESP_LOGE(tag, "init: falha ao criar fila de mensagens");
        return ESP_FAIL;
    }

    esp_err_t esp_ret;

    esp_ret = esp_event_handler_register(
        WIFI_EVENT,
        WIFI_EVENT_STA_DISCONNECTED,
        orchestrator_link_event_handler,
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "init: falha ao registrar evento");
        return esp_ret;
    }

    esp_ret = esp_event_handler_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        orchestrator_link_event_handler,
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "init: falha ao registrar evento");
        return esp_ret;
    }

    return esp_ret;
}

esp_err_t orchestrator_start(void)
{
    BaseType_t task_created = xTaskCreate(
        orchestrator_task, 
        "Orchestrator_Task", 
        8000, 
        NULL, 
        2, 
        NULL
    );

    return task_created == pdPASS ? ESP_OK : ESP_FAIL;
}