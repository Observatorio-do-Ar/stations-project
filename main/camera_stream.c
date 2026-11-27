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
#include <camera_mqtt_channel.h>
#include "i2c_bus.h"
#include "sht30_component.h"
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

static const char *TAG = "camera_stream";
static const uint64_t conexao_timeout = 10000;
static const uint16_t intervalo_ms = 5000;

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
    if (esp_ret) {
        ESP_LOGE(TAG, "Falha na inicialização do cliente mqtt");
    }

    esp_err_t mqtt_wait_connected = mqtt_service_wait_connected(conexao_timeout);
    if (mqtt_wait_connected != ESP_OK) {
        ESP_LOGE(TAG, "Timeout do cliente mqtt ao broker");
    }
    //ESP_LOGI(TAG, "Estado do cliente MQTT: %d", mqtt_service_get_state());

    /******************************************************************************************
    * Trecho de iniciação do barramento i2c
    */
    i2c_bus_init();

    /******************************************************************************************
    * Trecho de iniciação do sht30
    */
    sht30_init();
    sht30_data_t sht30_data = {0};

    /******************************************************************************************
    * Trecho de iniciação do driver da câmera
    */
    esp_ret = camera_service_init();
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Não foi possivel inicializar o driver da câmera");
        abort();
    }
    ESP_LOGI(TAG, "Driver de câmera iniciado");
    
    #if CONFIG_CAMERA_AF_SUPPORT
        esp_ret = camera_service_af_init();
        if (esp_ret != ESP_OK) {
            ESP_LOGW(TAG, "Não foi possível iniciar foco automático, erro %d", esp_ret);
        } else if (esp_ret == ESP_OK) {
            ESP_LOGW(TAG, "Foco automático iniciado");
        }
    #endif

    /* camera_service_frame_t* camera_service_frame = NULL;
    const uint8_t* camera_pix_frame = NULL;
    frame_pixformat_t camera_pix_format;
    size_t camera_pix_len;
    size_t camera_pix_width;
    size_t camera_pix_length; */
    
    /******************************************************************************************
    * Variáveis de envio do canal da câmera
    */
    time_t now;
    camera_mqtt_channel_result_t channel_ret;

    /******************************************************************************************
    * Trecho de LOG do heap
    */
    uint32_t free_heap = esp_get_free_heap_size();
    uint32_t min_free_heap = esp_get_minimum_free_heap_size();
    uint32_t free_internal = heap_caps_get_free_size(MALLOC_CAP_SPIRAM );
    uint32_t free_spiram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL );

    ESP_LOGI(TAG, "****************************************************");
    ESP_LOGI(TAG, "free heap: %" PRIu32, free_heap);
    ESP_LOGI(TAG, "min free heap: %" PRIu32, min_free_heap);
    ESP_LOGI(TAG, "free internal heap: %" PRIu32, free_internal);
    ESP_LOGI(TAG, "free spiram heap: %" PRIu32, free_spiram);
    
    /******************************************************************************************
    * Loop principal
    */
    while (1) 
    {    
        ESP_LOGI(TAG, "****************************************************");
        ESP_LOGI(TAG, "Inicio do Loop");

        // Make sure we are still connected
        if (xEventGroupGetBits(network_event_group) & WIFI_STA_CONNECTED_BIT) {
            ESP_LOGI(TAG, "Teste de Conexão: Ainda conectado à rede WiFi");
        } else {
            ESP_LOGW(TAG, "Teste de Conexão: Conexão Perdida");
            //abort();
        }

        esp_ret = sht30_read(&sht30_data);
        ESP_LOGI(TAG,"Temperatura: %.2f  Umidade: %.2f",  sht30_data.sht30_temp, sht30_data.sht30_hum);
        /* esp_ret = camera_service_capture(&camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Falha ao capturar imagem");
        }

        camera_pix_frame = camera_service_frame_data(camera_service_frame);
        if (camera_pix_frame)
        {
            ESP_LOGI(TAG, "Ponteiro para quadro de pixel recebido !");
        }
        
        camera_pix_format = camera_service_frame_format(camera_service_frame);
        ESP_LOGI(TAG, "Formato de pixel: %d", camera_pix_format);

        camera_pix_len = camera_service_frame_len(camera_service_frame);
        ESP_LOGI(TAG, "Bytes ocupados pelo pixel: %lu", camera_pix_len);

        camera_pix_width = camera_service_frame_width(camera_service_frame);
        ESP_LOGI(TAG, "Largura de pixel: %lu", camera_pix_width);

        camera_pix_length = camera_service_frame_length(camera_service_frame);
        ESP_LOGI(TAG, "Comprimento de pixel: %lu", camera_pix_length);

        const char * data= "imagem_capturada!";
        mqtt_service_publish("respira/teste", data, strlen(data), 1, false);
        
        mqtt_service_publish("respira/camera", camera_pix_frame, camera_pix_len, 0, false);

        esp_ret = camera_service_frame_release(camera_service_frame);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(TAG, "Falha ao liberar buffer");
            abort();
        } */
        time(&now);
        channel_ret = camera_mqtt_channel_send(now, true);
        ESP_LOGI(TAG, "Retorno do canal: %d", channel_ret);

        free_heap = esp_get_free_heap_size();
        min_free_heap = esp_get_minimum_free_heap_size();
        free_internal = heap_caps_get_free_size(MALLOC_CAP_SPIRAM );
        free_spiram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL );

        ESP_LOGI(TAG, "free heap: %" PRIu32, free_heap);
        ESP_LOGI(TAG, "min free heap: %" PRIu32, min_free_heap);
        ESP_LOGI(TAG, "free internal heap: %" PRIu32, free_internal);
        ESP_LOGI(TAG, "free spiram heap: %" PRIu32, free_spiram);


        // Delay
        vTaskDelay(intervalo_ms / portTICK_PERIOD_MS);
    }
}