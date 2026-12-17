#ifndef STORAGE_SERVICE_H
#define STORAGE_SERVICE_H

#include "esp_err.h"
#include <stdbool.h>

/* Devem substituir os mais antigos */
esp_err_t storage_service_save_measuring(const char *buf_in, size_t buf_len);
esp_err_t storage_service_save_log(const char *buf_in, size_t buf_len);

/* Verifica se existe payload armazenado */
bool storage_service_is_there_measuring(void);
bool storage_service_is_there_log(void);

/* Entrega o mais velho armazenado */
esp_err_t storage_service_read_measuring(char *buf_out, size_t *buf_len);  
esp_err_t storage_service_read_log(char *buf_out, size_t *buf_len);

/* Chamado somente quando o ultimo enviado for confirmado */
esp_err_t storage_service_measuring_acked(void);
esp_err_t storage_service_log_acked(void);

#endif //STORAGE_SERVICE_H