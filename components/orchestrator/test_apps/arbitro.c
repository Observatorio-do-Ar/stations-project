#include <stdbool.h>
#include <stdio.h>

typedef enum {LINK_RESTORATION, COMMAND_PROCESSING, MONITORING_CYCLE, PAYLOAD_RETRANSMISSION, IDLE} states_t;

// stubs no lugar dos componentes reais:
static bool fake_log_disp, fake_dados_disp, fake_ha_log, fake_ha_meas, has_link_been_restored, has_command_pending, has_cycle_interval_expired;

bool log_mqtt_channel_available(void)        { return fake_log_disp; }
bool monitoring_mqtt_channel_available(void) { return fake_dados_disp; }
bool nvm_is_there_log(void)                  { return fake_ha_log; }
bool nvm_is_there_measuring(void)            { return fake_ha_meas; }

bool is_link_next(void)                          { return has_link_been_restored; }
bool is_command_next(void)                       { return has_command_pending; }
bool is_cycle_next(void)                         { return has_cycle_interval_expired; }
bool is_retransmission_next(void)
{
    return (nvm_is_there_log() && log_mqtt_channel_available()) ||
        (nvm_is_there_measuring() && monitoring_mqtt_channel_available());
}

states_t decide_next_state(void)
{
    if (is_link_next()) return LINK_RESTORATION;
    
    else if (is_command_next()) return COMMAND_PROCESSING;
    
    else if (is_cycle_next()) return MONITORING_CYCLE;

    else if (is_retransmission_next()) return PAYLOAD_RETRANSMISSION;
    
    return IDLE;
}

#define CHECK(esperado) printf(#esperado " %s\n", decide_next_state() == esperado ? "PASS" : "FAIL")

static void reset(void)
{
    fake_dados_disp = fake_ha_meas = fake_log_disp = fake_ha_log = false;
    has_command_pending = has_cycle_interval_expired = has_link_been_restored = false;
}


int main(void) {
    reset(); has_link_been_restored = true; has_command_pending = true;
    CHECK(LINK_RESTORATION);

    reset(); has_command_pending = true; has_cycle_interval_expired = true;
    CHECK(COMMAND_PROCESSING);

    reset(); has_cycle_interval_expired = true; fake_dados_disp = fake_ha_meas = true;
    CHECK(MONITORING_CYCLE);

    reset(); fake_dados_disp = fake_ha_meas = true;
    CHECK(PAYLOAD_RETRANSMISSION);

    reset();
    CHECK(IDLE);

    // complete: ciclo vence retransmissão, e um caso sem nada -> IDLE
}