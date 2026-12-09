#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "orchestrator.h"
#include "include/orchestrator_fsm.h"
#include "message_types.h"
#include <stdint.h>

#define CYCLE_INTERVAL_US ((int64_t) 2 * 60 * 1000000) 

static orchestrator_fsm_conditions_t system_current_conditions = {0};

static bool message_recv(message_data_t* msg_out, int64_t msg_timeout);
static void message_handler(message_data_t* msg_out);
static void state_handler(states_t current_state);




void orchestrator_task(void* pv_parameters)
{
    states_t current_state = IDLE;
    int64_t monitoring_cycle_due_us = esp_timer_get_time();
    int64_t time_left_to_cycle_us = 0;
    message_data_t msg_recvd = {0};
    
    while (1) {
        if (current_state == IDLE) {
            time_left_to_cycle_us = monitoring_cycle_due_us - esp_timer_get_time();
            if (time_left_to_cycle_us <= 0) {time_left_to_cycle_us = 0; }

            if (message_recv(&msg_recvd, time_left_to_cycle_us)) 
            {
                message_handler(&msg_recvd);
            }

            current_state = orchestrator_fsm_decide_state();
        }

        state_handler(current_state);

        if (current_state == MONITORING_CYCLE) {
            monitoring_cycle_due_us = esp_timer_get_time() + CYCLE_INTERVAL_US;
        }

        current_state = IDLE;
    }
}