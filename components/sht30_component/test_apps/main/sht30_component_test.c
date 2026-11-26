#include "driver/i2c_types.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "sht30_component.h"
#include "i2c_bus.h"
#include <stdint.h>
#include <stdlib.h>

static const char* tag = "sht30_component_test";
const uint16_t delay = 3000;

void app_main(){
    esp_err_t esp_ret;

    i2c_bus_init();

    while (1) {
        ESP_LOGI(tag, "****************************************************");
        ESP_LOGI(tag, "Inicio do teste");
    
        esp_ret = sht30_init();
        if (esp_ret != ESP_OK) {
            ESP_LOGE(tag,"Falha ao iniciar o SHT30");
            abort();
        }
        ESP_LOGI(tag,"SHT30 iniciado com sucesso");
    
        ESP_LOGI(tag, "Tentativa de dupla inicialização do SHT30");
        esp_ret = sht30_init();
        ESP_LOGI(tag, "Resultado %s", esp_err_to_name(esp_ret));
    
        ESP_LOGI(tag, "Tentativa de desinicialização SHT30");
        esp_ret = sht30_deinit();
        if (esp_ret == ESP_OK) {
            ESP_LOGI(tag,"Sucesso em remover dispositivo");
        }

        esp_ret = sht30_deinit();
        vTaskDelay(pdMS_TO_TICKS(delay));
    }

}