#ifndef SHT30_COMPONENT
#define SHT30_COMPONENT
#include "esp_err.h"
#include <stdint.h>

typedef struct sht30_data_t {
    float sht30_temp;
    float sht30_hum;
} sht30_data_t;

esp_err_t sht30_init(void);
esp_err_t sht30_deinit(void);
esp_err_t sht30_read(sht30_data_t* ret_sht30_data);
esp_err_t sht30_probe(void);

#endif //SHT30_COMPONENT
