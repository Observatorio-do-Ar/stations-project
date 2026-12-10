#ifndef ORCHESTRATOR_FSM_H
#define ORCHESTRATOR_FSM_H
#include <stdbool.h>

typedef enum {
    LINK_RESTORATION = 0, 
    COMMAND_PROCESSING, 
    MONITORING_CYCLE, 
    PAYLOAD_RETRANSMISSION, 
    IDLE
} states_t;

typedef struct {
    bool link_restored_pending;
    bool command_pending;
    bool cycle_due;
    bool retransmission_possible;
} orchestrator_fsm_conditions_t;

states_t orchestrator_fsm_decide_state(const orchestrator_fsm_conditions_t* conditions);

#endif //ORCHESTRATOR_FSM_H