#ifndef ORCHESTRATOR_H
#define ORCHESTRATOR_H
#include "orchestrator_fsm.h"
#include "esp_err.h"
#include "esp_log.h"


esp_err_t orchestrator_init(void);
esp_err_t orchestrator_start(void);

#endif //ORCHESTRATOR_H