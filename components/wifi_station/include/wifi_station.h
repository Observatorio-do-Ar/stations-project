#ifndef WIFI_STATION_H
#define WIFI_STATION_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

/**
* @brief Bits de eventos para eventos WiFi
*/
#define WIFI_STA_CONNECTED_BIT BIT0
#define WIFI_STA_IPV4_OBTAINED_BIT BIT1
//#define WIFI_STA_IPV6_OBTAINED_BIT BIT2

/**
* @brief Inicializa WiFi em modo estação
* Define uma interface WiFi e conecta à uma rede WiFi.
* Usa-se o grupo de evento para esperar por uma conexão e recebimento de IP.
*
* Você precisa chamar esp_netif_init() e esp_event_loop_create_default()
* antes dessa função ser chamada.
*
* @param[in] event_group ponteiro para um grupo de evento relacionado a eventos
*                        WiFi e IP. Passe NULL para usar o ponteiro estático existente
*                        depois da função já ter sido chamada anteriormente.
*
* @return
*   - ESP_OK
*   - ESP_ERR_INVALID_ARG
*   - ESP_ERR_NO_MEM
*   - ESP_ERR_INVALID_STATE
*   - Outros: Verifique a tabela de erros em esp_err.h
*/
esp_err_t wifi_sta_init(EventGroupHandle_t event_group);

/**
* @brief Desativar WiFi
*
* @return
*    - ESP_OK
*    - ESP_ERR_INVALID_STATE
*    - Outros: Verifique a tabela de erros em esp_err.h
*/
esp_err_t wifi_sta_stop(void);

/**
* @brief Tenta reestabelecer a conexão
*
* @return
    - ESP_OK
    - Outros: os mesmos erros das chamadas de init e stop
*/
esp_err_t wifi_sta_reconnect(void);

/**
* @brief Retorna o MAC da interface station
*
* @return
*   - ESP_OK
*   - ESP_ERR_INVALID_ARG   
*/
esp_err_t wifi_sta_get_mac(uint8_t mac_out[6]);

/**
* @brief Retorna o RSSI
*
* @return
*   - ESP_OK
*   - ESP_ERR_INVALID_ARG   
*   - ESP_ERR_INVALID_STATE   
*/
esp_err_t wifi_sta_get_rssi(int *rssi);
#endif //WIFI_STATION_H