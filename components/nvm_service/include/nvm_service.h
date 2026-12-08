#ifndef NVM_SERVICE_H
#define NVM_SERVICE_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

// ESTADO ATUAL: STUB

esp_err_t nvm_save_measuring(const uint8_t *buf, size_t len);
esp_err_t nvm_save_log(const uint8_t *buf, size_t len);

bool nvm_is_there_measuring(void);
bool nvm_is_there_log(void);      
esp_err_t nvm_read_next_measuring(uint8_t *buf, size_t *len);  
esp_err_t nvm_confirm_measuring_sent(void);
esp_err_t nvm_read_next_log(uint8_t *buf, size_t *len);
esp_err_t nvm_confirm_log_sent(void);

#endif //NVM_SERVICE_H