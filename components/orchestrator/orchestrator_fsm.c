#include "orchestrator_fsm.h"

static bool is_link_next(void);        
static bool is_command_next(void);     
static bool is_cycle_next(void);       
static bool is_retransmission_next(void);

states_t decide_next_state(void)
{
    if (is_link_next()) return LINK_RESTORATION;
    
    else if (is_command_next()) return COMMAND_PROCESSING;
    
    else if (is_cycle_next()) return MONITORING_CYCLE;

    else if (is_retransmission_next()) return PAYLOAD_RETRANSMISSION;
    
    return IDLE;
}