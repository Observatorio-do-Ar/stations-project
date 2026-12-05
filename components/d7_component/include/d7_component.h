#ifndef D7_COMPONENT_H
#define D7_COMPONENT_H
#include "esp_err.h"
#include <stdint.h>

typedef struct {
    uint16_t pm1_0_cf1, pm2_5_cf1, pm10_cf1;
    uint16_t pm1_0_amb, pm2_5_amb, pm10_amb;
    uint16_t cnt_0_3um, cnt_0_5um, cnt_1_0um;
    uint16_t cnt_2_5um, cnt_5_0um, cnt_10um;
    uint8_t version;
    uint8_t error_code;
} pm_d7_data_t;

esp_err_t pm_d7_init(void);
esp_err_t pm_d7_read(pm_d7_data_t *pm_d7_data_out, uint32_t timeout_ms);
esp_err_t pm_d7_deinit(void);
#endif //D7_COMPONENT_H