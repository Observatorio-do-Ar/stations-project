#ifndef CAMERA_SERVICE_H
#define CAMERA_SERVICE_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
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

typedef enum {
    CAMERA_SERVICE_ABSENT = 0,   /* default: init nunca chamado */
    CAMERA_SERVICE_OK,
    CAMERA_SERVICE_ERROR
} camera_service_state_t;

typedef struct camera_service_frame camera_service_frame_t;

esp_err_t camera_service_init(void);
esp_err_t camera_service_af_init(void);

esp_err_t camera_service_capture(camera_service_frame_t** out);
esp_err_t camera_service_frame_release(camera_service_frame_t *frame);
const uint8_t *camera_service_frame_data(const camera_service_frame_t* frame);
esp_err_t camera_service_orientation(bool vflip, bool h_mirror);

bool  camera_service_is_init(void);

camera_service_state_t camera_service_get_state(void);
esp_err_t camera_service_get_config(uint16_t *width, uint16_t *height, uint8_t *jpeg_quality);


size_t camera_service_frame_len(const camera_service_frame_t *frame);
frame_pixformat_t camera_service_frame_format(const camera_service_frame_t* frame);

/* 
* To-Do: Verificar a necessidade dessas funções.
* A nova camera_service_get_config já devolve
* essas informações de jeito melhor.
*/
size_t camera_service_frame_length(const camera_service_frame_t *frame);
size_t camera_service_frame_width(const camera_service_frame_t *frame);
#endif //CAMERA_SERVICE_H