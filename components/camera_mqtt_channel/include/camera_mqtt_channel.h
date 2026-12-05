#ifndef CAMERA_MQTT_CHANNEL_H
#define CAMERA_MQTT_CHANNEL_H

#include <time.h>
#include <stdbool.h>

typedef enum camera_mqtt_channel_result_t{
    IMG_OK = 0,
    IMG_INVALID_STATE,
    IMG_CAPTURE_FAIL,
    IMG_CAPTURE_INVALID,
    IMG_DISCARDED,
    IMG_CHANNEL_UNAVAILABLE,
    IMG_TOPIC_ERR,
    IMG_SEND_FAIL
} camera_mqtt_channel_result_t;

camera_mqtt_channel_result_t camera_mqtt_channel_send(time_t timestamp, bool cicle_valid);

#endif //CAMERA_MQTT_CHANNEL_H
