#include "esp_err.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_types.h"
#include "esp_system.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"
#include <stddef.h>

#include "wifi_station.h"
#include "camera_service.h"
#include "mqtt_service.h"
#include "clock_sync.h"
#include <camera_mqtt_channel.h>
#include "i2c_bus.h"
#include "sht30_component.h"
#include "d7_component.h"
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <inttypes.h>
#include <string.h>
#include "esp_timer.h"
#include "freertos/task.h"
#include "orchestrator.h"

static const char *TAG = "main_app";



void app_main(void)
{
    esp_err_t esp_ret;
    
    /******************************************************************************************
    * Trecho de inicialização do Loop de Eventos padrão
    */

    // Criar grupo de eventos que monitora os estados da conexão 
    EventGroupHandle_t network_event_group = xEventGroupCreate();
    if (network_event_group == NULL) {
        abort();
    }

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
    * Trecho de inicialização do relógio
    */
    ESP_ERROR_CHECK_WITHOUT_ABORT(clock_sync_init());

    /******************************************************************************************
    * Trecho de conexão WiFi
    */
    // Iniciar conexão WiFi em modo estação
    ESP_ERROR_CHECK(wifi_sta_init(network_event_group));

    /******************************************************************************************
    * Trecho de iniciação do serviço MQTT
    */
    ESP_ERROR_CHECK_WITHOUT_ABORT(mqtt_service_init());

    /******************************************************************************************
    * Trecho de iniciação do sensor PM_D7
    */
    ESP_ERROR_CHECK_WITHOUT_ABORT(pm_d7_init());

    /******************************************************************************************
    * Trecho de iniciação do barramento i2c
    */
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_bus_init());

    /******************************************************************************************
    * Trecho de iniciação do sht30
    */
    ESP_ERROR_CHECK_WITHOUT_ABORT(sht30_init());

    /******************************************************************************************
    * Trecho de iniciação do driver da câmera
    */
    
    #if CONFIG_CAMERA_SERVICE
        esp_ret = camera_service_init();
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Não foi possivel inicializar o driver da câmera (%s)", esp_err_to_name(esp_ret));
        } else {
            ESP_LOGI(TAG, "Driver de câmera iniciado");
        }

        if (esp_ret == ESP_OK) {
            uint8_t af_init_tries = 0;
            while (camera_service_af_init() != ESP_OK && af_init_tries < 5) {
                ESP_LOGW(TAG, "Erro ao iniciar foco automático");
                ESP_LOGW(TAG, "Tentando iniciar foco automático novamente");
                vTaskDelay(pdMS_TO_TICKS(1500));
                af_init_tries++;
            }
        }
    #endif  
    
    /******************************************************************************************
    * Trecho de iniciação do orquestrador (máquina de estados)
    */
    ESP_ERROR_CHECK(orchestrator_init());
    ESP_ERROR_CHECK(orchestrator_start());
}