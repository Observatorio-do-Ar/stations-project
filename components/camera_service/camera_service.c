#include "camera_pinout.h"
#include "camera_service.h"
#include "esp_camera.h"
#include "esp_camera_af.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "sdkconfig.h"
#include "sensor.h"
#include <stdint.h>

/***********************************************
* Bits de Event Group
*/
#define CAMERA_INIT_BIT BIT0

/***********************************************
* Etiqueta para debug
*/
static const char *TAG = "camera_service";

/***********************************************
* Variáveis globais estáticas
*/
static camera_config_t camera_config;
static EventGroupHandle_t camera_events;
static camera_service_state_t camera_state = CAMERA_SERVICE_ABSENT;

/***********************************************
* Definição de funções privada
*/
static frame_pixformat_t enum_from_cameralib(pixformat_t f)
{
    switch (f) {
        case PIXFORMAT_RGB565:    return    FRAME_PIXFORMAT_RGB565;    
        case PIXFORMAT_YUV422:    return    FRAME_PIXFORMAT_YUV422;
        case PIXFORMAT_YUV420:    return    FRAME_PIXFORMAT_YUV420;
        case PIXFORMAT_GRAYSCALE: return    FRAME_PIXFORMAT_GRAYSCALE;
        case PIXFORMAT_JPEG:      return    FRAME_PIXFORMAT_JPEG;
        case PIXFORMAT_RGB888:    return    FRAME_PIXFORMAT_RGB888;
        case PIXFORMAT_RAW:       return    FRAME_PIXFORMAT_RAW;
        case PIXFORMAT_RGB444:    return    FRAME_PIXFORMAT_RGB444;
        case PIXFORMAT_RGB555:    return    FRAME_PIXFORMAT_RGB555;
        case PIXFORMAT_RAW8:      return    FRAME_PIXFORMAT_RAW8;
        default:                  return    FRAME_UNSPECIFIED;
    }
}

/***********************************************
* Definição de funções publicas
*/

esp_err_t camera_service_init(void)
{   
    if (camera_service_is_init()) return ESP_OK;

    camera_events = xEventGroupCreate();
    if (!camera_events){
        ESP_LOGE(TAG, "Init: Sem memória para grupo de eventos");
        return ESP_ERR_NO_MEM;
    }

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

    .pixel_format = PIXFORMAT_JPEG, //YUV422,GRAYSCALE,RGB565,JPEG
    .frame_size = FRAMESIZE_QHD,    //QQVGA-UXGA, For ESP32, do not use sizes above QVGA when not JPEG. The performance of the ESP32-S series has improved a lot, but JPEG mode always gives better frame rates.

    .jpeg_quality = 12, //0-63, for OV series camera sensors, lower number means higher quality
    .fb_count = 2,       //When jpeg mode is used, if fb_count more than one, the driver will work in continuous mode.
    .fb_location = CAMERA_FB_IN_PSRAM,
    .grab_mode = CAMERA_GRAB_LATEST,
    .jpeg_buffer_size = 0, //Set to a custom size in bytes for JPEG mode, or 0 to use the default size
    };
    ESP_LOGI(TAG, "Configurações de câmera carregadas");

    esp_err_t esp_ret = esp_camera_init(&camera_config);
    if (esp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro na inicialização do driver da câmera");
        vEventGroupDelete(camera_events);
        camera_events = NULL;
        camera_state = CAMERA_SERVICE_ERROR;
        return esp_ret;
    }
    
    esp_ret = camera_service_orientation(CONFIG_CAMERA_VFLIP, CONFIG_CAMERA_HMIRROR);
    if (esp_ret == ESP_OK) {
        ESP_LOGI(TAG, "Init: Espelhamento aplicado");
    }

    camera_state = CAMERA_SERVICE_OK;
    xEventGroupSetBits(camera_events, CAMERA_INIT_BIT);
    return ESP_OK;
}

esp_err_t camera_service_af_init(void)
{
    sensor_t *img_sensor = esp_camera_sensor_get();
    if (!img_sensor) {
        ESP_LOGE(TAG, "AF: Sem referencia para o sensor");
        return ESP_FAIL;
    }

    if (!esp_camera_af_is_supported(img_sensor)) {
        ESP_LOGE(TAG, "AF: Auto Foco não suportado pela câmera");
        return ESP_FAIL;
    }

    esp_camera_af_config_t af_config = {
        .mode = ESP_CAMERA_AF_MODE_AUTO,
        .timeout_ms = CONFIG_CAMERA_AF_DEFAULT_TIMEOUT_MS
    };

    // To-do: Aprimorar tratamento de erro
    esp_err_t esp_ret = esp_camera_af_init(img_sensor, &af_config);
    if (esp_ret != ESP_OK) {
        ESP_LOGW(TAG, "AF: Falha ao iniciar foco automatico");
        return ESP_FAIL;
    }

    return ESP_OK;

}

esp_err_t camera_service_capture(camera_service_frame_t** out)
{   
    if (!out) {
        ESP_LOGE(TAG, "Capture: endereço nulo");
        return ESP_ERR_INVALID_ARG;
    }
    *out = NULL;

    ESP_LOGI(TAG, "Capturando Imagem...");
    camera_fb_t *camera_fb = esp_camera_fb_get();
    if (!camera_fb) {
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Imagem capturada com sucesso");

    *out = (camera_service_frame_t*) camera_fb;
    return ESP_OK;
}

esp_err_t camera_service_frame_release(camera_service_frame_t *frame){
    if (!frame) {
        ESP_LOGE(TAG, "Frame Release: Buffer vazio");
        return ESP_OK;
    }
    esp_camera_fb_return((camera_fb_t*)frame);
    return ESP_OK;
}

const uint8_t *camera_service_frame_data(const camera_service_frame_t* frame){
    if (!frame) {
        ESP_LOGE(TAG, "Frame Data: Handle fb vazio");
        return NULL;
    }

    uint8_t *pix_buf = ((camera_fb_t *)frame)->buf;
    if (!pix_buf) {
        ESP_LOGE(TAG, "Frame Data: Ponteiro para dados de pixel nulo");
        return NULL;
    }

    return pix_buf;

} 

camera_service_state_t camera_service_get_state(void) { return camera_state; }

esp_err_t camera_service_get_config(uint16_t *width, uint16_t *height, uint8_t *jpeg_quality)
{   
    if (width == NULL || height == NULL || jpeg_quality == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!camera_service_is_init()) {
        *width = 0;
        *height = 0;
        *jpeg_quality = 0;
        return ESP_ERR_INVALID_STATE;
    }

    sensor_t *s = esp_camera_sensor_get();
    if (s == NULL) {
        *width = 0;
        *height = 0;
        *jpeg_quality = 0;
        return ESP_ERR_CAMERA_NOT_DETECTED;
    }
    framesize_t frame_size = s->status.framesize;

    *width = resolution[frame_size].width;
    *height = resolution[frame_size].height;
    *jpeg_quality = s->status.quality;
    return ESP_OK;
}

bool camera_service_is_init(void){
    if (!camera_events) {
        ESP_LOGD(TAG, "Grupo de eventos não iniciado");
        return false;
    }
    return(((xEventGroupGetBits(camera_events) & CAMERA_INIT_BIT) != 0));
}

frame_pixformat_t camera_service_frame_format(const camera_service_frame_t* frame){
    if (!frame) {
        ESP_LOGE(TAG, "Frame Format: Handle fb vazio");
        return FRAME_UNSPECIFIED;
    }

    frame_pixformat_t pix_format = enum_from_cameralib(
        ((camera_fb_t*)frame)->format
    );

    return pix_format;
}

size_t camera_service_frame_len(const camera_service_frame_t *frame){
    if (!frame) {
        ESP_LOGE(TAG, "Frame Len: Handle fb vazio");
        return 0;
    }

    return ((camera_fb_t*)frame)->len;
}

size_t camera_service_frame_width(const camera_service_frame_t *frame){
    if (!frame) {
        ESP_LOGE(TAG, "Frame Width: Handle fb vazio");
        return 0;
    }

    return ((camera_fb_t*)frame)->width;
}

size_t camera_service_frame_length(const camera_service_frame_t *frame){
    if (!frame) {
        ESP_LOGE(TAG, "Frame Length: Handle fb vazio");
        return 0;
    }

    return ((camera_fb_t*)frame)->height;
}

esp_err_t camera_service_orientation(bool b_vflip, bool b_hflip){

    sensor_t* s = esp_camera_sensor_get();
    if (!s) {
        ESP_LOGE(TAG, "Orientation: Sensor não iniciado");
        return ESP_ERR_INVALID_STATE;
    }

    if (!s->set_vflip || !s->set_hmirror) {
        ESP_LOGW(TAG, "Orientation: Espelhamento indisponivel");
        return ESP_ERR_NOT_SUPPORTED;
    }

    s->set_vflip(s, b_vflip);
    s->set_hmirror(s, b_hflip);
    
    return ESP_OK;
}