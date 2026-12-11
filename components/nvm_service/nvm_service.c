#include "nvm_service.h"

esp_err_t nvm_save_measuring(const char *buf, size_t len)
{
    return ESP_OK;
}

esp_err_t nvm_save_log(const char *buf, size_t len)
{
    return ESP_OK;
}

bool nvm_is_there_measuring(void)
{
    return false;
}

bool nvm_is_there_log(void)
{
    return false;
}

esp_err_t nvm_read_next_measuring(char *buf, size_t *len)
{
    return ESP_ERR_NOT_FOUND;
}

esp_err_t nvm_confirm_measuring_sent(void)
{
    return ESP_OK;
}

esp_err_t nvm_read_next_log(char *buf, size_t *len)
{
    return ESP_ERR_NOT_FOUND;
}

esp_err_t nvm_confirm_log_sent(void)
{
    return ESP_OK;
}