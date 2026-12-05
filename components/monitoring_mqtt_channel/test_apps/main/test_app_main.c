#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/projdefs.h"
#include <stdint.h>
#include <stdlib.h>

#include "wifi_station.h"
#include "mqtt_service.h"
#include "monitoring_channel_test.h"

static const char *TAG = "test_mqtt_service";
static const uint64_t conexao_timeout = 10000;

void app_main(void)
{
    esp_err_t esp_ret;

    /******************************************************************************************
    * Trecho de inicialização do Loop de Eventos padrão
    */
    // Tipo que armazena os bits de eventos devolvidos por chamadas bloqueantes
    EventBits_t network_event_bits;

    // Criar grupo de eventos que monitora os estados da conexão
    EventGroupHandle_t network_event_group = xEventGroupCreate();

    // Criar loop de eventos padrão
    esp_ret = esp_event_loop_create_default();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao criar evento de loop padrão", esp_ret);
        abort();
    }

    /******************************************************************************************
    * Trecho de inicialização da partição NVS
    */
    // Iniciar partição NVS
    esp_ret = nvs_flash_init();

    // Verificar paǵinas e versão do NVS
    if (esp_ret == ESP_ERR_NVS_NO_FREE_PAGES || esp_ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        esp_ret = nvs_flash_init();
    }
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao inicializar NVS", esp_ret);
        abort();
    }

    /******************************************************************************************
    * Trecho de inicialização da pilha de rede esp_netif_t
    */
    // Iniciar pilha de rede TCP/IP
    esp_ret = esp_netif_init();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao inicializar pilha de rede", esp_ret);
        abort();
    }

    /******************************************************************************************
    * Trecho de conexão WiFi
    */
    // Iniciar conexão WiFi em modo estação
    esp_ret = wifi_sta_init(network_event_group);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro (%d): Falha ao iniciar conexão WiFi", esp_ret);
        abort();
    }

    // Bloquear tarefa esperando a conexão com o ponto de acesso
    ESP_LOGI(TAG, "Aguardando conexão com ponto de acesso...");
    network_event_bits = xEventGroupWaitBits(
        network_event_group,
        WIFI_STA_CONNECTED_BIT,
        pdFALSE,
        pdTRUE,
        pdMS_TO_TICKS(conexao_timeout)
    );
    if ((network_event_bits & WIFI_STA_CONNECTED_BIT) == 0) {
        ESP_LOGE(TAG, "Não foi possivel conectar ao ponto de acesso");
        abort();
    }

    // Bloquear tarefa esperando IP vindo do DHCP
    ESP_LOGI(TAG, "Aguardando endereço IP...");
    network_event_bits = xEventGroupWaitBits(
        network_event_group,
        WIFI_STA_IPV4_OBTAINED_BIT,
        pdFALSE,
        pdTRUE,
        pdMS_TO_TICKS(conexao_timeout)
    );
    if ((network_event_bits & WIFI_STA_IPV4_OBTAINED_BIT) == 0) {
        ESP_LOGE(TAG, "Não foi possivel receber endereço IP");
        abort();
    }
    ESP_LOGI(TAG, "Conectado à rede");

    /******************************************************************************************
    * Trecho de iniciação do serviço MQTT
    */
    esp_ret = mqtt_service_init();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha na inicialização do cliente mqtt (%s)", esp_err_to_name(esp_ret));
        return;
    }

    /******************************************************************************************
    * Testes de mqtt_service_publish_tracked e mqtt_service_wait_ack
    * (a própria função espera a conexão com o broker)
    */
    monitoring_channel_test_run();

    ESP_LOGI(TAG, "Testes finalizados");
}
