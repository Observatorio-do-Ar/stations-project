#ifndef JSON_SERIALIZER_H
#define JSON_SERIALIZER_H

#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Tamanho máximo, em caracteres e sem o terminador, de um payload de
 * monitoramento. O pior caso (todos os campos no valor máximo e a versão com
 * 32 caracteres) fica abaixo disso.*/
enum {JS_MONITORING_MAX_LEN = 800};

/* Tamanho de buffer que sempre basta: o payload mais o terminador. */
enum {JS_MONITORING_BUF_SIZE = (JS_MONITORING_MAX_LEN + 1)};

/* Máximo de caracteres da versão do firmware */
enum {JS_FW_VERSION_MAX_LEN  = 32};

/* Instantes aceitos: de 1970-01-01T00:00:00Z a 9999-12-31T23:59:59Z. */
static const int64_t JS_TIMESTAMP_MAX = 253402300799LL;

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

/**
 * @brief Serializa o payload de monitoramento em JSON compacto no buffer buf, com
 * terminador. Escreve o tamanho em *out_len (sem o terminador). out_len pode
 * ser NULL.
 *
 * O campo "integral" vale 1 se o SHT30 e o PM estão presentes e 0 caso
 * contrário. A câmera não conta como sensor (FF-01-06).
 *
 * Em qualquer erro, *out_len (se não for NULL) vale 0 e buf (se não for NULL
 * e buf_size > 0) fica com o texto vazio.
 *
 * @note Precondições. O serializador não verifica, quem chama garante:
 *      - fw_version: ASCII imprimível, sem '"' nem '\', até
 *        JS_FW_VERSION_MAX_LEN caracteres (garantido pelo build do orquestrador).
 *      - temperature_c e humidity_pct: finitos, com módulo até 99999.99.
 *      - timestamp_s: de 0 até JS_TIMESTAMP_MAX, com time_t de 64 bits
 *        (garantido pelo build do relógio).
 *      - camera.state: um valor de js_camera_state_t. Valor inválido sai como
 *        "error".
 *
 * A análise de plausibilidade dos valores é responsabilidade de quem assina
 * o canal de monitoramento.
 *
 *  @return
 *      ESP_OK                 Payload escrito.
 *      ESP_ERR_INVALID_ARG    in, buf ou in->fw_version nulos, ou buf_size 0.
 *      ESP_ERR_INVALID_SIZE   Buffer pequeno. Nada além de buf_size é escrito e
 *                             buf fica com o texto vazio.
 */
esp_err_t js_monitoring_serialize(
    const js_monitoring_t *in,
    char *buf,
    size_t buf_size,
    size_t *out_len
);

#endif // JSON_SERIALIZER_H