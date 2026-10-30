#include "esp_err.h"
#include "esp_event.h"
#include "esp_event_base.h"
#include "esp_log.h"
#include "esp_log_level.h"
#include "esp_netif.h"
#include "esp_netif_types.h"
#include "esp_wifi.h"
#include "esp_wifi_netif.h"
#include "esp_wifi_types_generic.h"
#include "esp_private/wifi.h"
#include "freertos/idf_additions.h"
#include <stdint.h>
#include <string.h>
#include "wifi_station.h"

/***********************************************
* Etiqueta para debug
*/
static const char *TAG = "wifi_station";

/***********************************************
* Variáveis globais estáticas
*/
static esp_netif_t *s_wifi_netif = NULL;
static EventGroupHandle_t s_wifi_event_group = NULL;
static wifi_netif_driver_t s_wifi_driver = NULL;

/***********************************************
* Protótipos de funções privadas
*/
static void on_wifi_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

static void on_ip_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

static void wifi_start(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
);

/***********************************************
* Definição de funções privadas
*/
// Função operadora de evento para eventos WiFi
static void on_wifi_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    switch (event_id) {
        // Modo estação foi iniciado 
        case WIFI_EVENT_STA_START:
            if (s_wifi_netif != NULL) {
                wifi_start(s_wifi_netif, event_base, event_id, event_data);
            }
            break;

        // Modo estação foi interrompido
        case WIFI_EVENT_STA_STOP:
            if (s_wifi_netif != NULL) {
                esp_netif_action_stop(s_wifi_netif, event_base, event_id, event_data);
            }
            break;

        // Conectou a um ponto de acesso (AP)
        case WIFI_EVENT_STA_CONNECTED:
            //verificar existencia de interface de rede wifi
            if (s_wifi_netif == NULL) {
                ESP_LOGE(TAG, "WiFi não iniciado: operador de interface de rede wifi igual a nulo");
                return;
            }

            // Imprimir informação do ponto de acesso
            wifi_event_sta_connected_t *event_sta_connected = (wifi_event_sta_connected_t*) event_data;
            ESP_LOGE(TAG, "Conectado ao ponto de acesso");
            ESP_LOGE(TAG, "SSID: %s", (char*)event_sta_connected->ssid);
            ESP_LOGE(TAG, "Canal: %d", event_sta_connected->channel);
            ESP_LOGE(TAG, "Modo de Auth: %d", event_sta_connected->authmode);
            ESP_LOGE(TAG, "AID: %d", event_sta_connected->aid);

            //Registra função callback para recebimento de dados pelo driver wifi
            wifi_netif_driver_t driver = esp_netif_get_io_driver(s_wifi_netif);
            if (!esp_wifi_is_if_ready_when_started(driver)) {
                esp_err_t esp_ret = esp_wifi_register_if_rxcb(driver, esp_netif_receive, s_wifi_netif);

                if (esp_ret != ESP_OK) {
                    ESP_LOGE(TAG, "Falha ao registrar callback de recebimento de dados");
                    return;
                }
            }

            //Inicia o processo DHCP
            esp_netif_action_connected(s_wifi_netif, event_base, event_id, event_data);

            //Avisa no grupo de eventos que a estação está conectada a um ponto de acesso
            xEventGroupSetBits(s_wifi_event_group, WIFI_STA_CONNECTED_BIT);

        // Desconectado do ponto de acesso
        case WIFI_EVENT_STA_DISCONNECTED:
            if (s_wifi_netif != NULL) {
                esp_netif_action_disconnected(s_wifi_netif, event_base, event_id, event_data);
            }
            // Limpa bit que indica conexão WiFi
            xEventGroupClearBits(s_wifi_event_group, WIFI_STA_CONNECTED_BIT);

            #if CONFIG_WIFI_STA_AUTO_RECONNECT
                ESP_LOGE(TAG, "Tentando reconectar...");
                wifi_sta_reconnect();
            #endif //CONFIG_WIFI_STA_AUTO_RECONNECT

            break;
    }
}

//Função operadora de eventos para recebimento de endereço IP pelo DHCP
static void on_ip_event(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    esp_err_t esp_ret;

    switch (event_id) {

        case IP_EVENT_STA_GOT_IP:
            // verificar se ha operador de interface de rede válido
            if(s_wifi_netif == NULL){
                ESP_LOGE(TAG, "Operador de interface de rede igual nulo");
                return;
            }

            // notificar ao driver WiFi que um endereço ip foi obtido
            esp_ret = esp_wifi_internal_set_sta_ip();
            if (esp_ret != ESP_OK){
                ESP_LOGE(TAG, "Falha ao notificar driver WiFi sobre IP");
                return;
            }

            //Avisa no grupo de eventos que a estação recebeu um endereço IP
            xEventGroupSetBits(s_wifi_event_group, WIFI_STA_IPV4_OBTAINED_BIT);
            
            //Extrai informaçoes do endereço IP
            ip_event_got_ip_t *event_ip = (ip_event_got_ip_t *)event_data;
            esp_netif_ip_info_t *ip_info = &event_ip->ip_info;

            //Imprime informações do endereço IP | To-do: Veificar maneira melhor de imprimir sem usar strings
            ESP_LOGI(TAG, "Endereço IPV4 obtido");
            ESP_LOGI(TAG, "IP:", IPSTR, IP2STR(&ip_info->ip));
            ESP_LOGI(TAG, "Mascara de Rede:", IPSTR, IP2STR(&ip_info->netmask));
            ESP_LOGI(TAG, "Gateway:", IPSTR, IP2STR(&ip_info->gw));
            break;
        
        case IP_EVENT_STA_LOST_IP:
            xEventGroupClearBits(s_wifi_event_group, WIFI_STA_IPV4_OBTAINED_BIT);
            ESP_LOGI(TAG, "Endereço IP perdido");
            break;
        
        default:
            ESP_LOGI(TAG, "Evento não tratado: %li", event_id);
        break;
    }
}
