#include "i2c_bus.h"
#include "driver/i2c_master.h"
#include "driver/i2c_types.h"
#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "soc/clk_tree_defs.h"
#include "soc/gpio_num.h"
#include <stdint.h>
#include <stdbool.h>

// Variaveis estáticas de 
static const char* tag = "i2c_bus";
static bool b_i2c_init = false;

static i2c_master_bus_handle_t i2c_bus;
static const i2c_port_num_t i2c_port = CONFIG_I2C_BUS_PORT;
static const gpio_num_t i2c_sda_pin = CONFIG_I2C_BUS_SDA_PIN;
static const gpio_num_t i2c_scl_pin = CONFIG_I2C_BUS_SCL_PIN;
static const uint8_t i2c_glitch_ign_cnt = CONFIG_I2C_BUS_GLITCH_IGN_CNT;
#ifdef CONFIG_I2C_BUS_INTERNAL_PULLUP
    static const uint32_t i2c_pullup_bool = true;
#else 
    static const uint32_t i2c_pullup_bool = false;
#endif

esp_err_t i2c_bus_init(void){
    if (b_i2c_init) {
        ESP_LOGW(tag, "Init: barramento %d já iniciado", i2c_port);
        return ESP_OK;
    }
    esp_err_t esp_ret;

    i2c_master_bus_config_t bus_config = {
        .i2c_port = i2c_port,
        .sda_io_num = i2c_sda_pin,
        .scl_io_num = i2c_scl_pin,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = i2c_glitch_ign_cnt,
        .flags.enable_internal_pullup = i2c_pullup_bool
    };

    esp_ret = i2c_new_master_bus(&bus_config, &i2c_bus);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Init: falha ao iniciar barramento I2C - %s", esp_err_to_name(esp_ret));
        b_i2c_init = false;
        return esp_ret;
    }
    
    b_i2c_init = true;
    return esp_ret;
}

esp_err_t i2c_bus_deinit(void){
    esp_err_t esp_ret;

    if (!b_i2c_init) {
        ESP_LOGW(tag, "Deinit: Barramento I2C não foi iniciado");
        return ESP_OK;
    }

    esp_ret = i2c_del_master_bus(i2c_bus);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Deinit: Falha ao desinicializar barramento");
        return esp_ret;
    }
    b_i2c_init = false;
    return esp_ret;
}

esp_err_t i2c_bus_get_handle(i2c_master_bus_handle_t *ret_i2c_bus_handle){
    esp_err_t esp_ret;

    if (ret_i2c_bus_handle == NULL) {
        ESP_LOGE(tag, "Get_Handle: Chamada Nula");
        return ESP_ERR_INVALID_ARG;
    }

    esp_ret = i2c_master_get_bus_handle(CONFIG_I2C_BUS_PORT, ret_i2c_bus_handle);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(tag, "Get_Bus: falha ao resgatar barramento I2C - %s", esp_err_to_name(esp_ret));
        *ret_i2c_bus_handle = NULL; 
        return esp_ret;
    }

    return esp_ret;
}

