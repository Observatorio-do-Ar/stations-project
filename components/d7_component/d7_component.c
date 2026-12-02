#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "d7_component.h"
#include "sdkconfig.h"
#include <stddef.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdint.h>
#include <stdbool.h>

static const char* tag = "d7_component";

static const uart_port_t uart_num = CONFIG_D7_UART_BUS_PORT;
static const int uart_buffer_size = (1024 * 2);

static bool b_pm_d7_init = false;
static const uint8_t pm_d7_rx = CONFIG_D7_UART_RX;
static const uint8_t pm_d7_tx = CONFIG_D7_UART_TX;
enum {PM_D7_FRAME_LEN = 32};


static bool pm_d7_checksum(const uint8_t * data, size_t data_len)
{
    if (data == NULL || data_len < 3) {
        return false;
    }
    uint16_t calculated_checksum = 0;
    for (size_t idx = 0; idx < data_len-2; idx++) {
        calculated_checksum += data[idx];
    }
    uint16_t received_checksum = ((uint16_t )data[data_len-2] << 8) | data[data_len-1];
    ESP_LOGD(
        tag,
        "Checksum Recebido: %" PRIu16 "| Calculado: %" PRIu16, 
        received_checksum, calculated_checksum
    );
    return calculated_checksum == received_checksum;
}

static esp_err_t pm_d7_parse_frame(const uint8_t* frame, pm_d7_data_t *pm_d7_data_out){

    if (frame[0] != 0x42 || frame[1] != 0x4D || frame[2] != 0x00 || frame[3] != 0x1C) {
        ESP_LOGW(
            tag, 
            "Read: Cabeçalho inválido (%02X %02X %02X %02X)", 
            frame[0], frame[1], frame[2], frame[3]
        );
        return ESP_ERR_INVALID_RESPONSE;
    }

    bool b_checksum_ok = pm_d7_checksum(frame, PM_D7_FRAME_LEN);
    if (!b_checksum_ok) {
        ESP_LOGW(tag, "Read: Falha de checksum");
        return ESP_ERR_INVALID_CRC;
    }

    pm_d7_data_out->pm1_0_cf1  = ((uint16_t)frame[4] << 8)  | frame[5];
    pm_d7_data_out->pm2_5_cf1  = ((uint16_t)frame[6] << 8)  | frame[7];
    pm_d7_data_out->pm10_cf1   = ((uint16_t)frame[8] << 8)  | frame[9];

    pm_d7_data_out->pm1_0_amb  = ((uint16_t)frame[10] << 8) | frame[11];
    pm_d7_data_out->pm2_5_amb  = ((uint16_t)frame[12] << 8) | frame[13];
    pm_d7_data_out->pm10_amb   = ((uint16_t)frame[14] << 8) | frame[15];

    pm_d7_data_out->cnt_0_3um  = ((uint16_t)frame[16] << 8) | frame[17];
    pm_d7_data_out->cnt_0_5um  = ((uint16_t)frame[18] << 8) | frame[19];
    pm_d7_data_out->cnt_1_0um  = ((uint16_t)frame[20] << 8) | frame[21];
    pm_d7_data_out->cnt_2_5um  = ((uint16_t)frame[22] << 8) | frame[23];
    pm_d7_data_out->cnt_5_0um  = ((uint16_t)frame[24] << 8) | frame[25];
    pm_d7_data_out->cnt_10um   = ((uint16_t)frame[26] << 8) | frame[27];

    pm_d7_data_out->version    = frame[28];
    pm_d7_data_out->error_code = frame[29];

    return ESP_OK;
}

esp_err_t pm_d7_init(void)
{
    esp_err_t esp_ret;

    if (b_pm_d7_init) {
        return ESP_OK;
    }

    uart_config_t uart_config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    esp_ret = uart_param_config(uart_num, &uart_config);

    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Falha ao configurar UART");
        return esp_ret;
    }

    esp_ret = uart_set_pin(
        uart_num,
        pm_d7_tx,
        pm_d7_rx,
        -1,
        -1,
        UART_PIN_NO_CHANGE,
        UART_PIN_NO_CHANGE
    );

    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Falha ao definir pinos UART");
        return esp_ret;
    }
   
    esp_ret = uart_driver_install(
        uart_num, 
        uart_buffer_size, 
        0, 
        0, 
        NULL, 
        0
    );

    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Falha ao iniciar driver UART");
        return esp_ret;
    }

    b_pm_d7_init = true;
    return esp_ret;
}

esp_err_t pm_d7_read(pm_d7_data_t *pm_d7_data_out, uint32_t timeout_ms)
{   
    if (pm_d7_data_out == NULL) {
        ESP_LOGE(tag, "Read: ponteiro inválido");
        return ESP_ERR_INVALID_ARG;
    }

    if (!b_pm_d7_init) {
        return ESP_ERR_INVALID_STATE;
    }

    uart_flush_input(uart_num);
    
    uint8_t data[PM_D7_FRAME_LEN] = {0};
    TickType_t start_tick = xTaskGetTickCount();
    TickType_t timeout_ticks = pdMS_TO_TICKS(timeout_ms);
    esp_err_t last_err = ESP_ERR_TIMEOUT;

    while ((xTaskGetTickCount() - start_tick) < timeout_ticks) {
        int len = uart_read_bytes(uart_num, &data[0], 1, pdMS_TO_TICKS(30));
        if (len < 0) {
            ESP_LOGE(tag, "Read: Falha ao ler byte de sincronismo");
            return ESP_FAIL;
        }
        if (len != 1 || data[0] != 0x42) {
            continue; // Próxima tentativa de ler o byte inicial
        }

        TickType_t elapsed = xTaskGetTickCount() - start_tick;
        TickType_t remaining = (timeout_ticks > elapsed) ? (timeout_ticks - elapsed) : 0;

        len =  uart_read_bytes(uart_num, &data[1], 31, remaining);
        if (len < 0) {
            ESP_LOGE(tag, "Read: Falha ao ler bytes restantes da fila RX");
            return ESP_FAIL;
        }
        if (len < 31) {
            ESP_LOGW(tag, "Read: Quadro incompleto (%d/31 bytes)", len);
            continue;
        }

        esp_err_t esp_ret = pm_d7_parse_frame(data, pm_d7_data_out);
        
        if (esp_ret != ESP_OK) {
            last_err = esp_ret;
            continue;
        }
        return ESP_OK;
    }

    return last_err;
    
}

esp_err_t pm_d7_deinit(void)
{   
    if (!b_pm_d7_init) {
        return ESP_OK;
    }
    esp_err_t esp_ret = uart_driver_delete(uart_num);
    if (esp_ret == ESP_OK) {
        b_pm_d7_init = false;
    }
    return esp_ret;
}
