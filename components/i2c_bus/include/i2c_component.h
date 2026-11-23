#ifndef I2C_BUS
#define I2C_BUS

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"

esp_err_t i2c_bus_init();
esp_err_t i2c_bus_get_handle();

#endif //I2C_BUS