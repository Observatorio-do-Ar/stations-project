#include "sdkconfig.h"

// ESP32Cam (AiThinker) PIN Map
#if CONFIG_BOARD_ESP32CAM_AITHINKER

    #define CAM_PIN_PWDN 32
    #define CAM_PIN_RESET -1 //software reset will be performed
    #define CAM_PIN_XCLK 0
    #define CAM_PIN_SIOD 26
    #define CAM_PIN_SIOC 27

    #define CAM_PIN_D7 35
    #define CAM_PIN_D6 34
    #define CAM_PIN_D5 39
    #define CAM_PIN_D4 36
    #define CAM_PIN_D3 21
    #define CAM_PIN_D2 19
    #define CAM_PIN_D1 18
    #define CAM_PIN_D0 5
    #define CAM_PIN_VSYNC 25
    #define CAM_PIN_HREF 23
    #define CAM_PIN_PCLK 22

#elif CONFIG_BOARD_ESP32S3_WROOM // ESP32S3 (WROOM) PIN Map
    #define CAM_PIN_PWDN 38 //EASYEDA OK (Verificar com multimetro)
    #define CAM_PIN_RESET -1 // software reset will be performed
    #define CAM_PIN_VSYNC 6 //EASYEDA OK
    #define CAM_PIN_HREF 7  //EASYEDA OK
    #define CAM_PIN_PCLK 13 //EASYEDA OK
    #define CAM_PIN_XCLK 15 //EASYEDA OK
    #define CAM_PIN_SIOD 4  //EASYEDA OK
    #define CAM_PIN_SIOC 5  //EASYEDA OK
    #define CAM_PIN_D0 11   //EASYEDA OK
    #define CAM_PIN_D1 9    //EASYEDA OK
    #define CAM_PIN_D2 8 //EASYEDA OK
    #define CAM_PIN_D3 10 //EASYEDA OK
    #define CAM_PIN_D4 12 //EASYEDA OK
    #define CAM_PIN_D5 18 //EASYEDA OK
    #define CAM_PIN_D6 17 //EASYEDA OK
    #define CAM_PIN_D7 16 //EASYEDA OK
#elif CONFIG_BOARD_ESP32S3_GOOUUU // ESP32S3 (GOOUU TECH)
    #define CAM_PIN_PWDN -1
    #define CAM_PIN_RESET -1   //software reset will be performed
    #define CAM_PIN_VSYNC 6
    #define CAM_PIN_HREF 7
    #define CAM_PIN_PCLK 13
    #define CAM_PIN_XCLK 15
    #define CAM_PIN_SIOD 4
    #define CAM_PIN_SIOC 5
    #define CAM_PIN_D0 11
    #define CAM_PIN_D1 9
    #define CAM_PIN_D2 8
    #define CAM_PIN_D3 10
    #define CAM_PIN_D4 12
    #define CAM_PIN_D5 18
    #define CAM_PIN_D6 17
    #define CAM_PIN_D7 16

#elif CONFIG_BOARD_ESP32S3_XIAO // ESP32S3 (XIAO)
    #define CAM_PIN_PWDN -1
    #define CAM_PIN_RESET -1   //software reset will be performed
    #define CAM_PIN_VSYNC 38
    #define CAM_PIN_HREF 47
    #define CAM_PIN_PCLK 13
    #define CAM_PIN_XCLK 10
    #define CAM_PIN_SIOD 40
    #define CAM_PIN_SIOC 39
    #define CAM_PIN_D0 15
    #define CAM_PIN_D1 17
    #define CAM_PIN_D2 18
    #define CAM_PIN_D3 16
    #define CAM_PIN_D4 14
    #define CAM_PIN_D5 12
    #define CAM_PIN_D6 11
    #define CAM_PIN_D7 48
#endif
