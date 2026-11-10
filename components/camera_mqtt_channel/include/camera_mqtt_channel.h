#ifndef CAMERA_MQTT_CHANNEL_H
#define CAMERA_MQTT_CHANNEL_H

typedef enum camera_mqtt_channel_result_t{
    IMG_OK = 0,
    IMG_DISCARDED,
    IMG_CAPTURE_FAIL,
    IMG_SEND_FAIL
} camera_mqtt_channel_result_t;

camera_mqtt_channel_result_t camera_mqtt_channel_send();

#endif //CAMERA_MQTT_CHANNEL_H
