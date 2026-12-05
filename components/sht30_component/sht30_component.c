#include "driver/i2c_master.h"
#include "driver/i2c_types.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "hal/i2c_types.h"
#include "sht30_component.h"
#include "i2c_bus.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

static const char* tag = "sht30_component";
static bool b_sht30_init = false;

static const uint32_t sht30_scl_speed_hz = 100000;
static const uint16_t sht30_addr = 0x44;
static const uint8_t sht30_wait_resp = 30;
static const uint8_t sht30_cmd[2] = {0x24, 0x00};
static uint8_t sht30_data[6] = {0};

static i2c_master_dev_handle_t sht30_dev = NULL;
static i2c_master_bus_handle_t i2c_bus = NULL;

uint8_t sht30_crc(const uint8_t* data, size_t data_len){
    uint8_t crc = 0xFF;
    uint8_t poli = 0x31;

    for (int byte = 0; byte < data_len; byte++) {
        crc ^= data[byte];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x80) ? (crc << 1) ^ poli : (crc << 1);
        }
    }

    return crc;
}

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

    esp_ret = i2c_master_probe(i2c_bus, sht30_addr, 20);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Dispositivo não encontrado");
        return ESP_ERR_NOT_FOUND;
    }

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
    if (!b_sht30_init) {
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

esp_err_t sht30_read(sht30_data_t* ret_sht30_data){

    if (ret_sht30_data == NULL) {
        ESP_LOGE(tag, "Read: parametro nulo");
        return ESP_ERR_INVALID_ARG;
    }

    if (!b_sht30_init || i2c_bus == NULL) {
        ESP_LOGE(tag, "Read: Barramento ou componente não iniciado");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t esp_ret;

    esp_ret = i2c_master_transmit(
        sht30_dev,
        sht30_cmd,
        sizeof(sht30_cmd), 
        20
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Read: Erro ao transmitir comando - %s", esp_err_to_name(esp_ret));
        return esp_ret;
    }

    vTaskDelay(pdMS_TO_TICKS(sht30_wait_resp));


    esp_ret = i2c_master_receive(
        sht30_dev, 
        sht30_data, 
        sizeof(sht30_data), 
        20
    );
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Read: Erro ao receber dados - %s", esp_err_to_name(esp_ret));
        return esp_ret;
    }

    uint8_t crc_temp = sht30_crc(sht30_data, 2);
    uint8_t crc_hum = sht30_crc(sht30_data+3, 2);
    
    if (crc_temp != sht30_data[2] || crc_hum != sht30_data[5]) {
        ESP_LOGE(tag, "Read: Erro de CRC");
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t raw_temp = ((uint16_t) (sht30_data[0] << 8) | (sht30_data[1]));
    uint16_t raw_hum = ((uint16_t) (sht30_data[3] << 8) | (sht30_data[4]));

    (*ret_sht30_data).sht30_temp = -45.0f + 175.0f * (raw_temp/65535.0f);
    (*ret_sht30_data).sht30_hum = 100.0f * (raw_hum/65535.0f);

    return ESP_OK;

}

esp_err_t sht30_probe(void){
    if (!b_sht30_init || i2c_bus == NULL) {
        ESP_LOGE(tag, "Read: Barramento ou componente não iniciado");
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t esp_ret = i2c_master_probe(i2c_bus, sht30_addr, 20);
    return esp_ret;
}