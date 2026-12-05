#ifndef I2C_BUS
#define I2C_BUS

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"

esp_err_t i2c_bus_init(void);
esp_err_t i2c_bus_deinit(void);

/**
 * @brief Recupera handle do barramento I2C.
 * @param[out] ret_i2c_bus_handle barrmaneto i2c.
 * @return
 *      - ESP_OK: Barramento I2C recuperado com sucesso
 *      - ESP_ERR_INVALID_ARG: Argumento inválido (chamada nula).
 *      - ESP_ERR_INVALID_STATE: Estado inválido, barramento não iniciado.
 */
esp_err_t i2c_bus_get_handle(i2c_master_bus_handle_t *ret_i2c_bus_handle);

#endif //I2C_BUS