#include "orchestrator_fsm.h"
#include <stddef.h>

states_t orchestrator_fsm_decide_state(const orchestrator_fsm_conditions_t* conditions)
{
    if (conditions == NULL) {
        return IDLE;
    }

    if (conditions->link_restored_pending)   return LINK_RESTORATION;
    if (conditions->command_pending)         return COMMAND_PROCESSING;
    if (conditions->cycle_due)               return MONITORING_CYCLE;
    if (conditions->retransmission_possible) return PAYLOAD_RETRANSMISSION;
    
    return IDLE;
}