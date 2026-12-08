#ifndef COMMANDS_MQTT_CHANNEL_H
#define COMMANDS_MQTT_CHANNEL_H
#include <stdbool.h>

// ESTADO ATUAL: STUB

typedef enum { 
    CMD_RESET, 
    CMD_DIAGNOTICS, 
    CMD_UPDATE 
} command_t;

bool command_mqtt_channel_recv(command_t *cmd);

#endif