#include "driver/i2c_types.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "sht30_component.h"
#include "i2c_bus.h"
#include <stdint.h>
#include <stdlib.h>

static const char* tag = "sht30_component_test";
const uint16_t delay = 1000;

uint32_t free_heap;
uint32_t min_free_heap;
uint32_t free_internal;


static void print_heap(void) {
    free_heap = esp_get_free_heap_size();
    min_free_heap = esp_get_minimum_free_heap_size();
    free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL );

    ESP_LOGI(tag, "free heap: %" PRIu32, free_heap);
    ESP_LOGI(tag, "min free heap: %" PRIu32, min_free_heap);
    ESP_LOGI(tag, "free internal heap: %" PRIu32, free_internal);
}

void app_main(){
    esp_err_t esp_ret;

    ESP_LOGI(tag, "****************************************************");
    print_heap();

    i2c_bus_init();

    sht30_data_t sht30_data = {0};
    uint8_t sht30_tries = 0;
    bool sht30_absent = false;

    while (sht30_init() != ESP_OK) {
        ESP_LOGE(tag, "Falha ao iniciar o SHT30");
        print_heap();
        vTaskDelay(pdMS_TO_TICKS(delay));
    }

    while (1) {
    if (sht30_absent) {
        if (sht30_probe() == ESP_OK) {
            sht30_absent = false;
            sht30_tries = 0;
            ESP_LOGI(tag, "SHT30 voltou");
        } else {
            ESP_LOGE(tag, "SHT30 ainda não encontrado");
        }
    } else {
        esp_ret = sht30_read(&sht30_data);
        if (esp_ret == ESP_OK) {
            sht30_tries = 0;
            ESP_LOGI(tag, "Temperatura: %.2f  Umidade: %.2f",
                     sht30_data.sht30_temp, sht30_data.sht30_hum);
        } else {
            ESP_LOGE(tag, "Erro na leitura: %s", esp_err_to_name(esp_ret));
            if (esp_ret == ESP_ERR_INVALID_RESPONSE && ++sht30_tries >= 3) {
                sht30_absent = true;
                ESP_LOGE(tag, "SHT30 declarado ausente");
            }
        }
    }
    print_heap();
    vTaskDelay(pdMS_TO_TICKS(delay));
}

}