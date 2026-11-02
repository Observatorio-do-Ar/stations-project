#include "camera_pinout.h"
#include "camera_service.h"
#include "esp_camera.h"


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