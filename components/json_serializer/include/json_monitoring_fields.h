#ifndef JSON_MONITORING_H
#define JSON_MONITORING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Leitura do SHT30. Com present = false, o campo sai como null. */
typedef struct {
    bool  present;
    float temperature_c;
    float humidity_pct;
} js_sht30_t;

/* Leitura do sensor de PM. Com present = false, o campo sai como null. */
typedef struct {
    bool     present;
    uint16_t pm1_0_cf1, pm2_5_cf1, pm10_cf1;
    uint16_t pm1_0_amb, pm2_5_amb, pm10_amb;
    uint16_t cnt_0_3um, cnt_0_5um, cnt_1_0um;
    uint16_t cnt_2_5um, cnt_5_0um, cnt_10um;
    uint8_t  version;
    uint8_t  error_code;
} js_pm_t;

/* Dados de um heap*/
typedef struct {
    uint32_t total;
    uint32_t free;
    uint32_t min_free;
    uint32_t largest_free_block;
} js_heap_t;

typedef enum {
    JS_CAMERA_ABSENT = 0,
    JS_CAMERA_OK,
    JS_CAMERA_ERROR
} js_camera_state_t;

typedef struct {
    js_camera_state_t state;
    uint16_t          width;
    uint16_t          height;
    uint8_t           jpeg_quality;
} js_camera_t;

/* Dados de um ciclo de monitoramento, já lidos. */
typedef struct {
    int64_t     timestamp_s;     
    const char *fw_version;       
    uint8_t     mac[6];           /* MAC da interface Wi-Fi station */
    js_sht30_t  sht30;
    js_pm_t     pm;
    js_heap_t   internal;
    js_heap_t   spiram;
    uint32_t    uptime_s;
    bool        rssi_present;     /* false (sem Wi-Fi): rssi_dbm sai null */
    int16_t     rssi_dbm;
    js_camera_t camera;
} js_monitoring_t;

#endif