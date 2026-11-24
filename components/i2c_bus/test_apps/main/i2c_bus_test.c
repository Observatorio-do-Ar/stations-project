#include "driver/i2c_types.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "i2c_bus.h"
#include <stdint.h>
#include <stdlib.h>

static const char* tag = "i2c_bus_test";
const uint16_t delay = 3000;

void app_main(){
    esp_err_t esp_ret;
    i2c_master_bus_handle_t i2c_bus;

    while (1) {
        ESP_LOGI(tag, "****************************************************");
        ESP_LOGI(tag, "Inicio do teste");
    
        esp_ret = i2c_bus_init();
        if (esp_ret != ESP_OK) {
            ESP_LOGE(tag,"Falha ao iniciar o barramento");
            abort();
        }
        ESP_LOGI(tag,"Barramento iniciado com sucesso");
    
        esp_ret = i2c_bus_get_handle(&i2c_bus);
        if (esp_ret != ESP_OK) {
            ESP_LOGE(tag,"Falha ao resgatar handle");
            abort();
        }
        ESP_LOGI(tag,"Handle resgatado com sucesso");
    
        ESP_LOGI(tag, "Tentativa de dupla inicialização do barramento I2C");
        esp_ret = i2c_bus_init();
        ESP_LOGI(tag, "Resultado %s", esp_err_to_name(esp_ret));
    
        ESP_LOGI(tag, "Tentativa de desinicialização do barramento I2C");
        esp_ret = i2c_bus_deinit();
        if (esp_ret == ESP_OK) {
            ESP_LOGI(tag,"Sucesso em apagar barramento");
        }
        vTaskDelay(pdMS_TO_TICKS(delay));
    }

}