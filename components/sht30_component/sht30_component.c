#include "driver/i2c_master.h"
#include "driver/i2c_types.h"
#include "esp_err.h"
#include "esp_log.h"
#include "hal/i2c_types.h"
#include "sht30_component.h"
#include "i2c_bus.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

static const char* tag = "sht30_component";

static const uint16_t sht30_addr = 0x44;
static const uint32_t sht30_scl_speed_hz = 100000;
static uint8_t sht30_data[6] = {0};
static bool b_sht30_init = false;

static i2c_master_dev_handle_t sht30_dev;
static i2c_master_bus_handle_t i2c_bus;

esp_err_t sht30_init(void)
{   
    esp_err_t esp_ret;

    if (b_sht30_init) {
        ESP_LOGW(tag, "Init: SHT30 já foi iniciado");
        return ESP_OK;
    }

    esp_ret = i2c_bus_get_handle(&i2c_bus);
    if (esp_ret != ESP_OK || i2c_bus == NULL) {
        ESP_LOGE(tag, "Init: erro ao recuperar handle do barramento: %s", esp_err_to_name(esp_ret));
        return esp_ret;
    }
    ESP_LOGI(tag, "Init: Handle do barramento foi recuperado");

    i2c_device_config_t sht30_dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = sht30_addr,
        .scl_speed_hz = sht30_scl_speed_hz
    }; 

    esp_ret = i2c_master_bus_add_device(i2c_bus, &sht30_dev_config, &sht30_dev);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Init: erro ao adicionar dispositivo: %s", esp_err_to_name(esp_ret));
        return esp_ret;
    }
    ESP_LOGI(tag, "Init: SHT30 adicionado ao barramento");

    b_sht30_init = true;
    return esp_ret;
}

esp_err_t sht30_deinit(void){
    if (b_sht30_init == false) {
        ESP_LOGW(tag, "Deinit: SHT30 não está adicionado");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t esp_ret;

    if (sht30_dev == NULL) {
        ESP_LOGE(tag, "Deinit: dispositivo não foi adicionado");
        return ESP_ERR_INVALID_STATE;
    }
     
    esp_ret = i2c_master_bus_rm_device(sht30_dev);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Deinit: erro ao remover dispositivo: %s", esp_err_to_name(esp_ret));
        return esp_ret;
    }

    b_sht30_init = false;
    return esp_ret;
}