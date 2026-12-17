#include "storage_service.h"

esp_err_t storage_service_save_measuring(const char *buf, size_t len)
{
    return ESP_OK;
}

esp_err_t storage_service_save_log(const char *buf, size_t len)
{
    return ESP_OK;
}

bool storage_service_is_there_measuring(void)
{
    return false;
}

bool storage_service_is_there_log(void)
{
    return false;
}

esp_err_t storage_service_read_measuring(char *buf, size_t *len)
{
    return ESP_ERR_NOT_FOUND;
}

esp_err_t storage_service_measuring_acked(void)
{
    return ESP_OK;
}

esp_err_t storage_service_read_log(char *buf, size_t *len)
{
    return ESP_ERR_NOT_FOUND;
}

esp_err_t storage_service_log_acked(void)
{
    return ESP_OK;
}