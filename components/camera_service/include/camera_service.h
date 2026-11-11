#ifndef CAMERA_SERVICE_H
#define CAMERA_SERVICE_H

#include <stddef.h>
#include <stdbool.h>
#include "stddef.h"
#include "stdint.h"
#include "esp_err.h"

typedef enum {
    FRAME_PIXFORMAT_RGB565,    // 2BPP/RGB565
    FRAME_PIXFORMAT_YUV422,    // 2BPP/YUV422
    FRAME_PIXFORMAT_YUV420,    // 1.5BPP/YUV420
    FRAME_PIXFORMAT_GRAYSCALE, // 1BPP/GRAYSCALE
    FRAME_PIXFORMAT_JPEG,      // JPEG/COMPRESSED
    FRAME_PIXFORMAT_RGB888,    // 3BPP/RGB888
    FRAME_PIXFORMAT_RAW,       // RAW
    FRAME_PIXFORMAT_RGB444,    // 3BP2P/RGB444
    FRAME_PIXFORMAT_RGB555,    // 3BP2P/RGB555
    FRAME_PIXFORMAT_RAW8,      // RAW 8-bit
    FRAME_UNSPECIFIED,         // Unspecified format
} frame_pixformat_t;

typedef struct camera_service_frame camera_service_frame_t;

esp_err_t camera_service_init();
esp_err_t camera_service_af_init();
esp_err_t camera_service_capture(camera_service_frame_t** out);
const uint8_t *camera_service_frame_data(const camera_service_frame_t* frame);
esp_err_t camera_service_frame_release(camera_service_frame_t *frame);

bool  camera_service_is_init(void);
frame_pixformat_t camera_service_frame_format(const camera_service_frame_t* frame);
size_t camera_service_frame_len(const camera_service_frame_t *frame);
size_t camera_service_frame_width(const camera_service_frame_t *frame);
size_t camera_service_frame_length(const camera_service_frame_t *frame);

esp_err_t camera_service_orientation(bool vflip, bool h_mirror);

#endif //CAMERA_SERVICE_H