#include "camera_pinout.h"
#include "camera_service.h"
#include "esp_camera.h"
#include "esp_err.h"
#include "esp_log.h"


/***********************************************
* Etiqueta para debug
*/
static const char *TAG = "camera_service";

/***********************************************
* Definição de referência opaca
*/
struct camera_service_frame {
    camera_fb_t *fb;
};

/***********************************************
* Variáveis globais estáticas
*/
static camera_config_t camera_config;

/***********************************************
* Definição de funções privada
*/
static frame_pixformat_t enum_from_cameralib(frame_pixformat_t f)
{
    switch (f) {
        case FRAME_PIXFORMAT_RGB565:    return    PIXFORMAT_RGB565;    
        case FRAME_PIXFORMAT_YUV422:    return    PIXFORMAT_YUV422;
        case FRAME_PIXFORMAT_YUV420:    return    PIXFORMAT_YUV420;
        case FRAME_PIXFORMAT_GRAYSCALE: return    PIXFORMAT_GRAYSCALE;
        case FRAME_PIXFORMAT_JPEG:      return    PIXFORMAT_JPEG;
        case FRAME_PIXFORMAT_RGB888:    return    PIXFORMAT_RGB888;
        case FRAME_PIXFORMAT_RAW:       return    PIXFORMAT_RAW;
        case FRAME_PIXFORMAT_RGB444:    return    PIXFORMAT_RGB444;
        case FRAME_PIXFORMAT_RGB555:    return    PIXFORMAT_RGB555;
        case FRAME_PIXFORMAT_RAW8:      return    PIXFORMAT_RAW8;
        case FRAME_UNSPECIFIED:         return    FRAME_UNSPECIFIED;
    }
    return FRAME_UNSPECIFIED;
}

/***********************************************
* Definição de funções publicas
*/

esp_err_t camera_service_init()
{
    camera_config = (camera_config_t) {
    .pin_pwdn = CAM_PIN_PWDN,
    .pin_reset = CAM_PIN_RESET,
    .pin_xclk = CAM_PIN_XCLK,
    .pin_sccb_sda = CAM_PIN_SIOD,
    .pin_sccb_scl = CAM_PIN_SIOC,

    .pin_d7 = CAM_PIN_D7,
    .pin_d6 = CAM_PIN_D6,
    .pin_d5 = CAM_PIN_D5,
    .pin_d4 = CAM_PIN_D4,
    .pin_d3 = CAM_PIN_D3,
    .pin_d2 = CAM_PIN_D2,
    .pin_d1 = CAM_PIN_D1,
    .pin_d0 = CAM_PIN_D0,
    .pin_vsync = CAM_PIN_VSYNC,
    .pin_href = CAM_PIN_HREF,
    .pin_pclk = CAM_PIN_PCLK,

    //XCLK 20MHz or 10MHz for OV2640 double FPS (Experimental)
    .xclk_freq_hz = 20000000,
    .ledc_timer = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,

    .pixel_format = PIXFORMAT_RGB565, //YUV422,GRAYSCALE,RGB565,JPEG
    .frame_size = FRAMESIZE_QVGA,    //QQVGA-UXGA, For ESP32, do not use sizes above QVGA when not JPEG. The performance of the ESP32-S series has improved a lot, but JPEG mode always gives better frame rates.

    .jpeg_quality = 12, //0-63, for OV series camera sensors, lower number means higher quality
    .fb_count = 1,       //When jpeg mode is used, if fb_count more than one, the driver will work in continuous mode.
    .fb_location = CAMERA_FB_IN_PSRAM,
    .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
    .jpeg_buffer_size = 0, //Set to a custom size in bytes for JPEG mode, or 0 to use the default size
    };
    ESP_LOGI(TAG, "Configurações de câmera carregadas");

    esp_err_t esp_ret = esp_camera_init(&camera_config);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro na inicialização do driver da câmera");
        return esp_ret;
    }
    
    return ESP_OK;
}

/* esp_err_t camera_service_capture(uint8_t** out){

} */

/* esp_err_t camera_service_frame_release(const camera_service_frame_t *frame){

} */

/* const uint8_t *camera_service_frame_data(const camera_service_frame_t* frame){

} */

/* pixformat_t camera_service_frame_format(const camera_service_frame_t frame){

}  */

/* size_t camera_service_frame_len(const camera_service_frame_t *frame){

} */

/* size_t camera_service_frame_width(const camera_service_frame_t *frame){

} */

/* size_t camera_service_frame_legth(const camera_service_frame_t *frame){

}
 */