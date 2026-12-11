#include "esp_err.h"
#include "esp_event.h"
#include "esp_event_base.h"
#include "esp_mac.h"
#include "esp_log.h"
#include "esp_log_level.h"
#include "esp_netif.h"
#include "esp_netif_types.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_wifi_netif.h"
#include "esp_wifi_types_generic.h"
#include "esp_private/wifi.h"
#include <stdint.h>
#include <inttypes.h>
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
        case WIFI_EVENT_STA_CONNECTED:{
            //verificar existencia de interface de rede wifi
            if (s_wifi_netif == NULL) {
                ESP_LOGE(TAG, "WiFi não iniciado: operador de interface de rede wifi igual a nulo");
                return;
            }

            // Imprimir informação do ponto de acesso
            wifi_event_sta_connected_t *event_sta_connected = (wifi_event_sta_connected_t*) event_data;
            ESP_LOGI(TAG, "Conectado ao ponto de acesso");
            ESP_LOGI(TAG, "SSID: %s", (char*)event_sta_connected->ssid);
            ESP_LOGI(TAG, "Canal: %d", event_sta_connected->channel);
            ESP_LOGI(TAG, "Modo de Auth: %d", event_sta_connected->authmode);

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
            break;
        }
        // Desconectado do ponto de acesso
        case WIFI_EVENT_STA_DISCONNECTED:
            if (s_wifi_netif != NULL) {
                esp_netif_action_disconnected(s_wifi_netif, event_base, event_id, event_data);
            }
            // Limpa bit que indica conexão WiFi
            xEventGroupClearBits(s_wifi_event_group, WIFI_STA_CONNECTED_BIT);
            xEventGroupClearBits(s_wifi_event_group, WIFI_STA_IPV4_OBTAINED_BIT);

            wifi_event_sta_disconnected_t* event_disconnected = (wifi_event_sta_disconnected_t*) event_data;
            ESP_LOGW(TAG, "AP desconectada: %s", event_disconnected->ssid);
            ESP_LOGW(TAG, "Motivo da queda: %" PRIu8, event_disconnected->reason);

            #if CONFIG_WIFI_STA_AUTO_RECONNECT
                ESP_LOGW(TAG, "Tentando reconectar...");
                esp_wifi_connect();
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
            ESP_LOGI(TAG, "IP: " IPSTR, IP2STR(&ip_info->ip));
            ESP_LOGI(TAG, "Mascara de Rede: " IPSTR, IP2STR(&ip_info->netmask));
            ESP_LOGI(TAG, "Gateway: " IPSTR, IP2STR(&ip_info->gw));
            //ESP_LOGI(TAG, "Free heap size: %" PRIu32 , esp_get_free_heap_size());
            //ESP_LOGI(TAG, "Min free heap size: %" PRIu32 , esp_get_minimum_free_heap_size());
            break;
        
        case IP_EVENT_STA_LOST_IP:
            xEventGroupClearBits(s_wifi_event_group, WIFI_STA_IPV4_OBTAINED_BIT);
            ESP_LOGI(TAG, "Endereço IP perdido");
            break;
        
        default:
            ESP_LOGI(TAG, "Evento não tratado: %" PRIi32, event_id);
        break;
    }
}

static void wifi_start(
    void *esp_netif, 
    esp_event_base_t base,
    int32_t event_id, 
    void *data
)
{
    uint8_t mac_addr[6] = {0};
    esp_err_t esp_ret;

    // Extrair driver wifi a partir da interface de rede
    wifi_netif_driver_t driver = esp_netif_get_io_driver(esp_netif);
    if (driver == NULL) {
        ESP_LOGE(TAG, "Falha ao extrair o driver WiFi");
        return;
    }

    // Extrair endereço mac do driver wifi estação
    if ((esp_ret = esp_wifi_get_if_mac(driver, mac_addr)) != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao extrair endereço MAC ");
        return;
    }

    ESP_LOGI(
        TAG, 
        "WiFi MAC address: %02x:%02x:%02x:%02x:%02x:%02x",
        mac_addr[0], 
        mac_addr[1], 
        mac_addr[2], 
        mac_addr[3], 
        mac_addr[4], 
        mac_addr[5]
    );

    // Registar funções callback de alocação e desalocação de buffers no driver de WiFi
    esp_ret = esp_wifi_internal_reg_netstack_buf_cb(
        esp_netif_netstack_buf_ref, 
        esp_netif_netstack_buf_free
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Error (%d): Falha no registro de callback do driver", esp_ret);
        return;
    }

    // Definir endereço MAC na interface de rede WiFi
    esp_ret = esp_netif_set_mac(esp_netif, mac_addr);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao definir MAC da interface de rede");
        return;
    }

    // Iniciar interface de rede WiFi
    esp_netif_action_start(esp_netif, base, event_id, data);

    // Conectando ao ponto de acesso
    ESP_LOGI(TAG, "Conectando ao ponto de acesso %s...", CONFIG_WIFI_STA_SSID);
    esp_ret = esp_wifi_connect();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha em conectar ao ponto de acesso");
    }
}

/***********************************************
* Definição de funções publicas (wifi_station.h)
*/
 // Inicializar interface de rede e driver WiFi em modo estação
esp_err_t wifi_sta_init(EventGroupHandle_t event_group)
{
    esp_err_t esp_ret;
    ESP_LOGI(TAG, "Iniciando WiFi em modo estação...");

    if (event_group != NULL) {
        s_wifi_event_group = event_group;
    }
    if (s_wifi_event_group == NULL) {
        ESP_LOGE(TAG, "Operador do grupo de evento igual a nulo");
        return ESP_ERR_INVALID_ARG;
    }

    // Criar configuração padrão de interface de WiFi
    esp_netif_config_t netif_cfg = ESP_NETIF_DEFAULT_WIFI_STA();

    // Criar interface de rede WiFi com a configuração padrão criada
    s_wifi_netif = esp_netif_new(&netif_cfg);
    if (s_wifi_netif == NULL) {
        ESP_LOGE(TAG, "Falha ao criar interface de rede WiFi");
        return ESP_ERR_NO_MEM;
    }

    // Criar adaptador entre driver WiFi e a interface de rede WiFi esp_netif_t
    s_wifi_driver = esp_wifi_create_if_driver(WIFI_IF_STA);
    if (s_wifi_driver == NULL) {
        ESP_LOGE(TAG, "Falha ao criar driver WiFi");
        wifi_sta_stop();
        return ESP_ERR_NO_MEM;
    }

    // Atrelar interface de rede WiFi ao adaptador de driver WiFi 
    esp_ret = esp_netif_attach(s_wifi_netif, s_wifi_driver);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao atrelar interface de rede WiFi ao driver WiFi");
        wifi_sta_stop();
        return esp_ret;
    }

    /***********************************************
    * Registro de funções operadores dos eventos WiFi e IP que
    * vão ser enviados pelo driver WiFi
    */
    // Registrar evento Wifi: station start
    esp_ret = esp_event_handler_register(
        WIFI_EVENT, 
        WIFI_EVENT_STA_START,
        &on_wifi_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar função operadora do evento WIFI_EVENT_STA_START");
        wifi_sta_stop();
        return esp_ret;
    }

    // Registrar evento Wifi: station stop
    esp_ret = esp_event_handler_register(
        WIFI_EVENT, 
        WIFI_EVENT_STA_STOP,
        &on_wifi_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar função operadora do evento WIFI_EVENT_STA_STOP");
        wifi_sta_stop();
        return esp_ret;
    }

    // Registrar evento Wifi: station connected
    esp_ret = esp_event_handler_register(
        WIFI_EVENT, 
        WIFI_EVENT_STA_CONNECTED,
        &on_wifi_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar função operadora do evento WIFI_EVENT_STA_CONNECTED");
        wifi_sta_stop();
        return esp_ret;
    }

    // Registrar evento Wifi: station disconnected
    esp_ret = esp_event_handler_register(
        WIFI_EVENT, 
        WIFI_EVENT_STA_DISCONNECTED,
        &on_wifi_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar função operadora do evento WIFI_EVENT_STA_DISCONNECTED");
        wifi_sta_stop();
        return esp_ret;
    }

    // Registrar evento IP: station got IPv4 address
    esp_ret = esp_event_handler_register(
        IP_EVENT, 
        IP_EVENT_STA_GOT_IP,
        &on_ip_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar função operadora do evento IP_EVENT_STA_GOT_IP");
        wifi_sta_stop();
        return esp_ret;
    }

    esp_ret = esp_event_handler_register(
        IP_EVENT, 
        IP_EVENT_STA_LOST_IP,
        &on_ip_event, 
        NULL
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar função operadora do evento IP_EVENT_STA_LOST_IP");
        wifi_sta_stop();
        return esp_ret;
    }

    // Registrar operador de desligamento
    esp_ret = esp_register_shutdown_handler((shutdown_handler_t)esp_wifi_stop);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha de registrar operador de desligamento");
        wifi_sta_stop();
        return esp_ret;
    }

    // Criar configuração padrão de driver WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

    /***********************************************
    * Inicializa driver WiFi (PHY e MAC).
    * Aloca e carrega os recursos na memória
    */
    esp_ret = esp_wifi_init(&cfg);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao iniciar driver WiFi");
        wifi_sta_stop();
        return esp_ret;
    }

    // Define o modo do WiFi para estação
    esp_ret = esp_wifi_set_mode(WIFI_MODE_STA);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao definir o modo de wifi como estação");
        wifi_sta_stop();
        return esp_ret;
    }

    // Define o modo mínimo de autenticação
    #if CONFIG_WIFI_STA_AUTH_OPEN
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_OPEN;
    #elif CONFIG_WIFI_STA_AUTH_WEP
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WEP;
    #elif CONFIG_WIFI_STA_AUTH_WPA_PSK
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WPA_PSK;
    #elif CONFIG_WIFI_STA_AUTH_WPA2_PSK
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WPA2_PSK;
    #elif CONFIG_WIFI_STA_AUTH_WPA_WPA2_PSK
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WPA_WPA2_PSK;
    #elif CONFIG_WIFI_STA_AUTH_WPA3_PSK
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WPA3_PSK;
    #elif CONFIG_WIFI_STA_AUTH_WPA2_WPA3_PSK
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WPA2_WPA3_PSK;
    #elif CONFIG_WIFI_STA_AUTH_WAPI_PSK
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_WAPI_PSK;
    #else
        const wifi_auth_mode_t auth_mode = WIFI_AUTH_OPEN;
    #endif

    // Configure WPA3 SAE mode
    #if CONFIG_WIFI_STA_WPA3_SAE_PWE_HUNT_AND_PECK
        const wifi_sae_pwe_method_t sae_pwe_method = WPA3_SAE_PWE_HUNT_AND_PECK;
    #elif CONFIG_WIFI_STA_WPA3_SAE_PWE_H2E
        const wifi_sae_pwe_method_t sae_pwe_method = WPA3_SAE_PWE_HASH_TO_ELEMENT;
    #elif CONFIG_WIFI_STA_WPA3_SAE_PWE_BOTH
        const wifi_sae_pwe_method_t sae_pwe_method = WPA3_SAE_PWE_BOTH;
    #else
        const wifi_sae_pwe_method_t sae_pwe_method = WPA3_SAE_PWE_UNSPECIFIED;
    #endif

    /***********************************************
    * Definir configuração de conexão WiFi
    * Essas configuração pode ser salva na partição NVS
    */
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = CONFIG_WIFI_STA_SSID,
            .password = CONFIG_WIFI_STA_PASSWORD,
            .threshold.authmode = auth_mode,
            .sae_pwe_h2e = sae_pwe_method,
            .sae_h2e_identifier = CONFIG_WIFI_STA_WPA3_PASSWORD_ID,
        },
    };

    // Configurar conexão WiFi
    esp_ret = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Falha na configuração de WiFi");
        wifi_sta_stop();
        return esp_ret;
    }

    // Iniciar driver WiFi
    esp_ret = esp_wifi_start();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao iniciar driver WiFi");
        wifi_sta_stop();
        return esp_ret;
    }

    wifi_ps_type_t wifi_ps_mode;
    #if CONFIG_WIFI_STA_PS_MIN_MODE
        wifi_ps_mode = WIFI_PS_MIN_MODEM;
    #elif CONFIG_WIFI_STA_PS_MAX_MODE
        wifi_ps_mode = WIFI_PS_MAX_MODEM;
    #elif CONFIG_WIFI_STA_PS_NONE
        wifi_ps_mode = WIFI_PS_NONE;
    #endif

    esp_wifi_set_ps(wifi_ps_mode);
    ESP_LOGI(TAG, "Init: Modo PS: %d", wifi_ps_mode);
    return ESP_OK;
}


esp_err_t wifi_sta_stop(void)
{
    esp_err_t esp_ret;
    ESP_LOGI(TAG, "Parando WiFi...");

    /***********************************************
    * Desregistrar funções operadores dos eventos WiFi e IP que
    * vão ser enviados pelo driver WiFi
    */

    // Desregistrar operador de evento Wifi: station start
    esp_ret = esp_event_handler_unregister(
        WIFI_EVENT, 
        WIFI_EVENT_STA_START, 
        &on_wifi_event
    );
    if ( esp_ret == ESP_ERR_INVALID_STATE || esp_ret == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Stop: WIFI_EVENT_STA_START não precisa ser desregistrado");
    }
    else if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Stop: Falha ao desregistrar WIFI_EVENT_STA_START");
        return esp_ret;
    }

    // Desregistrar operador de evento Wifi: station stop
    esp_ret = esp_event_handler_unregister(
        WIFI_EVENT, 
        WIFI_EVENT_STA_STOP, 
        &on_wifi_event
    );
    if ( esp_ret == ESP_ERR_INVALID_STATE || esp_ret == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Stop: WIFI_EVENT_STA_STOP não precisa ser desregistrado");
    }
    else if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Stop: Falha ao desregistrar WIFI_EVENT_STA_STOP");
        return esp_ret;
    }

    // Desregistrar operador de evento Wifi: station connected
    esp_ret = esp_event_handler_unregister(
        WIFI_EVENT, 
        WIFI_EVENT_STA_CONNECTED, 
        &on_wifi_event
    );
    if ( esp_ret == ESP_ERR_INVALID_STATE || esp_ret == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Stop: WIFI_EVENT_STA_CONNECTED não precisa ser desregistrado");
    }else if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Stop: Falha ao desregistrar WIFI_EVENT_STA_CONNECTED");
        return esp_ret;
    }

    // Desregistrar operador de evento Wifi: station disconnected
    esp_ret = esp_event_handler_unregister(
        WIFI_EVENT, 
        WIFI_EVENT_STA_DISCONNECTED, 
        &on_wifi_event
    );
    if ( esp_ret == ESP_ERR_INVALID_STATE || esp_ret == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Stop: WIFI_EVENT_STA_DISCONNECTED não precisa ser desregistrado");
    }else if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Stop: Falha ao desregistrar WIFI_EVENT_STA_DISCONNECTED");
        return esp_ret;
    }

    // Desregistrar operador de evento IP: station got IP
    esp_ret = esp_event_handler_unregister(
        IP_EVENT, 
        IP_EVENT_STA_GOT_IP, 
        &on_ip_event
    );
    if ( esp_ret == ESP_ERR_INVALID_STATE || esp_ret == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Stop: IP_EVENT_STA_GOT_IP não precisa ser desregistrado");
    }else if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Stop: Falha ao desregistrar IP_EVENT_STA_GOT_IP");
        return esp_ret;
    }

    // Desregistrar operador de evento IP: station lost IP
    esp_ret = esp_event_handler_unregister(
        IP_EVENT, 
        IP_EVENT_STA_LOST_IP, 
        &on_ip_event
    );
    if ( esp_ret == ESP_ERR_INVALID_STATE || esp_ret == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Stop: IP_EVENT_STA_LOST_IP não precisa ser desregistrado");
    }else if (esp_ret != ESP_OK){
        ESP_LOGE(TAG, "Stop: Falha ao desregistrar IP_EVENT_STA_LOST_IP");
        return esp_ret;
    }

    // Desregistrar operador de evento de desligamento
    esp_ret = esp_unregister_shutdown_handler(
        (shutdown_handler_t)esp_wifi_stop
    );
    if (esp_ret == ESP_ERR_INVALID_STATE) {
        ESP_LOGI(TAG, "Operador de desligamento já foi desregistrado");
    } else if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao desregistrar operador de desligamento");
        return esp_ret;
    }

    // Disconnectar do ponto de acesso (AP)
    esp_ret = esp_wifi_disconnect();
    if ( (esp_ret == ESP_ERR_WIFI_NOT_INIT) || (esp_ret == ESP_ERR_WIFI_NOT_STARTED) ) {
        ESP_LOGI(TAG, "WiFi já foi desconectado");
    } else if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao desconectar do ponto de acesso", esp_ret);
        return esp_ret;
    }

    // Encerrar modo estação e desalocar bloco de controle da estação
    esp_ret = esp_wifi_stop();
    if (esp_ret == ESP_ERR_WIFI_NOT_INIT) {
        ESP_LOGI(TAG, "Driver WiFi já foi parado");
    } else if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao encerrar modo de estação wifi", esp_ret);
        return esp_ret;
    }

    /***********************************************
    * Desinicializar driver WiFi (PHY e MAC).
    * Desalocar os recursos alocados na memória pelo esp_wifi_init()
    * para a inicialização do driver WiFi
    */
    esp_ret = esp_wifi_deinit();
    if (esp_ret == ESP_ERR_WIFI_NOT_INIT) {
        ESP_LOGI(TAG, "Driver WiFi já foi desinicializado");
    } else if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao desalocar recursos do driver wifi", esp_ret);
        return esp_ret;
    }

    /***********************************************
    * Desalocar da memória o adaptador entre o driver WiFi (PHY e MAC) e
    * e a interface de rede esp_netif_t.
    */
    if (s_wifi_driver != NULL){
        esp_wifi_destroy_if_driver(s_wifi_driver);
        s_wifi_driver = NULL;
    }
    
    // Desalocar recursos da interface de rede wifi esp_netif_t
    if (s_wifi_netif != NULL) {
        esp_netif_destroy(s_wifi_netif);
    }

    if (s_wifi_event_group != NULL) {
        xEventGroupClearBits(s_wifi_event_group, WIFI_STA_CONNECTED_BIT);
        xEventGroupClearBits(s_wifi_event_group, WIFI_STA_IPV4_OBTAINED_BIT);
    }

    // Definir referencia de interface de rede para nulo
    s_wifi_netif = NULL;

    ESP_LOGI(TAG, "WiFi encerrado!");
    return ESP_OK;
}

esp_err_t wifi_sta_reconnect(void){
    esp_err_t esp_ret;

    // Encerrar conexão WiFi
    esp_ret = wifi_sta_stop();
    if (esp_ret != ESP_OK ) {
        ESP_LOGE(TAG, "Falha ao encerrar WiFi durante reconexão");
        return esp_ret;
    }

    // Iniciar conexão WiFi
    esp_ret = wifi_sta_init(NULL);
    if (esp_ret != ESP_OK ) {
        ESP_LOGE(TAG, "Falha ao iniciar WiFi durante reconexão");
        return esp_ret;
    }

    return ESP_OK;
}

esp_err_t wifi_sta_get_mac(uint8_t mac_out[6])
{
    if (mac_out == NULL) return ESP_ERR_INVALID_ARG;
    esp_err_t esp_ret = esp_read_mac(mac_out, ESP_MAC_WIFI_STA);

    if (esp_ret != ESP_OK) {
        memset(mac_out, 0, 6);
    }

    return esp_ret;
}

esp_err_t wifi_sta_get_rssi(int *rssi)
{
    if (rssi == NULL) return ESP_ERR_INVALID_ARG;

    esp_err_t esp_ret = esp_wifi_sta_get_rssi(rssi);
    if (esp_ret != ESP_OK) {
        *rssi = 0;
    }
    return esp_ret;
}