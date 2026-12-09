#ifndef ORCHESTRATOR_FSM_H
#define ORCHESTRATOR_FSM_H
typedef enum {
    LINK_RESTORATION = 0, 
    COMMAND_PROCESSING, 
    MONITORING_CYCLE, 
    PAYLOAD_RETRANSMISSION, 
    IDLE
} states_t;

states_t decide_next_state(void);

#endif //ORCHESTRATOR_FSM_H