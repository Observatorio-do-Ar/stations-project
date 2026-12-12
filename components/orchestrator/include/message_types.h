#ifndef MESSAGE_TYPES_H
#define MESSAGE_TYPES_H
#include "commands_mqtt_channel.h"
#include <stdint.h>
#include <stdbool.h>


typedef enum {
    SOURCE_LINK,
    SOURCE_COMMAND_CHANNEL,
} e_message_source_t;

typedef struct {
    e_message_source_t e_msg_source;
    union {
        command_t command;
        struct {
            int64_t instant_link_down;
            int64_t instant_link_up;
            bool instant_link_down_trusted;
            bool instant_link_up_trusted;
        } link_restablished;
    } data;
}  message_data_t;

#endif //MESSAGE_TYPES_H