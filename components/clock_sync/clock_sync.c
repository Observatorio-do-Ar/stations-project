#include "esp_err.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_event_base.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"

#include "esp_sntp.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"
#include "clock_sync.h"
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/time.h>
#include <time.h>

static const char* tag = "clock_sync";

#define MAX_TOLERANCE_MS ((int64_t)CONFIG_CLOCK_SYNC_ERROR_TOLERANCE_MS)
#define CLOCK_DRIFT_PPM ((int64_t)CONFIG_CLOCK_SYNC_CLK_DRIFT)
#define MAX_SYNC_AGE_S (MAX_TOLERANCE_MS * 1000LL / CLOCK_DRIFT_PPM)

_Static_assert(
    MAX_SYNC_AGE_S > (CONFIG_CLOCK_SYNC_UPDATE_DELAY_MS/1000LL),
    "O período de ressincronização precisa ser menor que a idade máxima de confiança"
);

_Static_assert(
    CONFIG_LWIP_SNTP_MAX_SERVERS >= 1,
    "A sincronização do relógio exige pelo menos um servidor SNTP"
);

_Static_assert(
    sizeof(time_t) >= 8, 
    "O tipo de dado time_t deve ocupar pelo menos 8 bytes"
);

/***********************************************
* Declaração de variáveis estáticas
*/
static const char *ntp_servers[] ={
    #if CONFIG_LWIP_SNTP_MAX_SERVERS >= 1
        CONFIG_CLOCK_SYNC_PRIMARY_NTP_SERVER,
    #endif

    #if CONFIG_LWIP_SNTP_MAX_SERVERS >= 2
        CONFIG_CLOCK_SYNC_SECUNDARY_NTP_SERVER,
    #endif

    #if CONFIG_LWIP_SNTP_MAX_SERVERS >= 3
        CONFIG_CLOCK_SYNC_TERTIARY_NTP_SERVER,
    #endif
};
static const size_t server_count = sizeof(ntp_servers) / sizeof(ntp_servers[0]);

static struct{
    portMUX_TYPE clock_syn_lock;
    int64_t last_time_synced;
    bool b_clock_synced;
    bool b_clock_sync_init;
} clock_sync_internal = {
    .clock_syn_lock = portMUX_INITIALIZER_UNLOCKED,
    .last_time_synced = 0,
    .b_clock_synced = false,    
    .b_clock_sync_init = false
};

/***********************************************
* Declaração de funções privadas
*/
static void sntp_ip_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

static void sntp_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

/***********************************************
* Definição de funções privadas
*/

static void sntp_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    const esp_netif_sntp_time_sync_t *sntp_sync = (const esp_netif_sntp_time_sync_t *)event_data;
    if (sntp_sync != NULL) {
        portENTER_CRITICAL(&(clock_sync_internal.clock_syn_lock));
            clock_sync_internal.last_time_synced = sntp_sync->tv.tv_sec;
            clock_sync_internal.b_clock_synced = true;
        portEXIT_CRITICAL(&(clock_sync_internal.clock_syn_lock));

        ESP_LOGI(tag, "SNTP sincronizado: %lld.%06ld (epoch UTC)",
                 (long long)sntp_sync->tv.tv_sec, (long)sntp_sync->tv.tv_usec);
    }
}

static void sntp_ip_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{   esp_err_t ret = esp_netif_sntp_start();
    if (ret != ESP_OK) {
        ESP_LOGW(tag, "Falha ao iniciar SNTP: %s", esp_err_to_name(ret));
    } 
} 

/***********************************************
* Definição de funções públicas
*/
esp_err_t clock_sync_init(void)
{
    if (clock_sync_internal.b_clock_sync_init) return ESP_OK;

    /*
    * Verifica se o loop padrão já foi criado ou então inicia.
    * O orquestrador vai garantir que o loop padrão já tenha sido
    * chamado
    */
    esp_err_t esp_ret = esp_event_loop_create_default();
    if (esp_ret != ESP_OK && esp_ret != ESP_ERR_INVALID_STATE) {
        return esp_ret;
    }

    /*
    * Configura serviço SNTP
    */
    esp_sntp_config_t sntp_config = { .num_of_servers = server_count, .start = false, .wait_for_sync = false };

    for (size_t idx = 0; idx < server_count; idx++) {
        sntp_config.servers[idx] = ntp_servers[idx];
    }
    
    sntp_set_sync_interval(CONFIG_CLOCK_SYNC_UPDATE_DELAY_MS);

    /*Cria serviço SNTP*/
    esp_ret = esp_netif_sntp_init(&sntp_config);
    if (esp_ret != ESP_OK) {
        return esp_ret;
    }


    /*
    * Registra callback da sincronização SNTP para atualizar
    * as variáveis de ultima sincronização e confiança
    */
    esp_ret = esp_event_handler_register(
        NETIF_SNTP_EVENT, 
        NETIF_SNTP_TIME_SYNC, 
        &sntp_event_handler, 
        NULL
    );
    if (esp_ret != ESP_OK){
        esp_netif_sntp_deinit();
        return esp_ret;
    }

    esp_ret = esp_event_handler_register(
        IP_EVENT, 
        IP_EVENT_STA_GOT_IP, 
        &sntp_ip_event_handler, 
        NULL
    );
    if (esp_ret != ESP_OK){
        esp_event_handler_unregister(NETIF_SNTP_EVENT, NETIF_SNTP_TIME_SYNC, &sntp_event_handler);
        esp_netif_sntp_deinit();
        return esp_ret;
    }

    esp_netif_t *esp_netif_handle = esp_netif_get_default_netif();
    if (esp_netif_handle != NULL && esp_netif_is_netif_up(esp_netif_handle)) {
        esp_netif_sntp_start();
    }

    clock_sync_internal.b_clock_sync_init = true;
    return esp_ret;
}

esp_err_t clock_sync_get_time_ref(clock_sync_s *time_ref_out)
{
    if (time_ref_out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    time_ref_out->timestamp_current = 0;
    time_ref_out->timestamp_last_synced = 0;
    time_ref_out->b_clock_trusted = false;
    
    if (!clock_sync_internal.b_clock_sync_init) {
        return ESP_ERR_INVALID_STATE;
    }


    bool b_synced = false;
    portENTER_CRITICAL(&(clock_sync_internal.clock_syn_lock));
        time_ref_out->timestamp_last_synced = clock_sync_internal.last_time_synced;
        b_synced = clock_sync_internal.b_clock_synced;
    portEXIT_CRITICAL(&(clock_sync_internal.clock_syn_lock));

    time_ref_out->timestamp_current = time(NULL);
    int64_t last_sync_age = time_ref_out->timestamp_current - time_ref_out->timestamp_last_synced;

    if (last_sync_age <= MAX_SYNC_AGE_S && b_synced) {
        time_ref_out->b_clock_trusted = true;
    }

    return ESP_OK;
}