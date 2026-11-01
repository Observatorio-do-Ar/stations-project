#include "freertos/idf_additions.h"
#ifndef WIFI_STATION_H

#include "esp_err.h"

/**
* @brief Bits de eventos para eventos WiFi
*/
#define WIFI_STA_CONNECTED_BIT BIT0
#define WIFI_STA_IPV4_OBTAINED_BIT BIT1
#define WIFI_STA_IPV6_OBTAINED_BIT BIT1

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
*/
esp_err_t wifi_station_init(EventGroupHandle_t event_group);

/**
* @brief Desativar WiFi
*
* @return
*   - ESP_OK
*/
esp_err_t wifi_station_stop(void);

/**
* @brief Tenta reestabelecer a conexão
*
* @return
*   - ESP_OK
*/
esp_err_t wifi_station_reconnect(void);
#endif //WIFI_STATION_H