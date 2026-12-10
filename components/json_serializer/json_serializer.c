#include "json_serializer.h"
#include "esp_err.h"
#include "esp_log.h"
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <inttypes.h>
#include <time.h>


const char* tag = "json_serializer";

/******************************************************************
* Struct de controle de escrita de payload.
* buf -> onde o payload é escrito
* buf_cap -> capacidade máxima do quanto pode ser escrito
* len_written -> quanto já foi escrito no buffer
* write-failed -> flag de falha na escrita
*/
typedef struct {
    char *buf;
    size_t buf_cap; //Capacidade total do buffer = JS_MONITORING_MAX_LEN + 1 (\0)
    size_t len_written;
    bool write_failed; 
} buf_info;

/******************************************************************
* Declaração de funções privadas
*/

// Escreve com vsnprintf num buffer do chamador.
static bool append_to_buf(buf_info* b_info, const char* fmt , ...)
    __attribute__((format(printf, 2, 3)));

/******************************************************************
* Definição de funções privadas
*/

static bool append_to_buf(buf_info* b_info, const char* fmt , ...)
{
    if (b_info == NULL || b_info->buf == NULL || fmt == NULL) {
        //esp_logx
        return false;
    }
    if (b_info->write_failed) {
        //esp_logx
        return false;
    }
    if (b_info->buf_cap == 0) {
        //esp_logx
        return false;
    }
    
    va_list args;
    va_start(args, fmt);
    
    char *buf_offset = b_info->buf + b_info->len_written;
    size_t buf_available_len = b_info->buf_cap - b_info->len_written;
    int n = vsnprintf(buf_offset, buf_available_len, fmt, args);
    va_end(args);

    if ( n < 0 || (size_t)n >= buf_available_len ) {
        //esp_logx
        b_info->buf[0] = '\0';
        b_info->len_written = 0;
        b_info->write_failed = true;
        return false;
    } 
    
    b_info->len_written += (size_t)n;
    return true;

    
}

static bool write_heap( buf_info* b_info, const js_heap_t heap)
{
    bool b_append_ok = append_to_buf(b_info,
        "{\"total\":%" PRIu32 ",\"free\":%" PRIu32 ",\"min_free\":%" PRIu32 ",\"largest_free_block\":%" PRIu32 "}", 
        heap.total,
        heap.free,
        heap.min_free,
        heap.largest_free_block
    );

    return b_append_ok;
}

static bool write_memory(
    buf_info* b_info, 
    const js_monitoring_t *in
)
{   
    if (b_info == NULL || in == NULL) {
        return false;
    }
    bool b_write_ret;

    b_write_ret = append_to_buf(b_info, ",\"memory\":{\"internal\":");  
    b_write_ret = write_heap(b_info, in->internal);
    b_write_ret = append_to_buf(b_info, ",\"spiram\":");    
    b_write_ret = write_heap(b_info, in->spiram);
    b_write_ret = append_to_buf(b_info, "}");  

    return b_write_ret;
}

static bool write_fixed2(buf_info *b_info, float value)
{   
    if (b_info == NULL) {
        return false;
    }
    return append_to_buf(b_info, "%.2f", (double)value);
}

static bool write_timestamp(buf_info *b_info, int64_t timestamp_s){
    if (b_info == NULL) {
        return false;
    }

    time_t t = (time_t)timestamp_s;
    struct tm utc_time = {0 };
    gmtime_r(&t, &utc_time);

    bool b_write_ret = append_to_buf(
        b_info, 
        "\"timestamp\":\"%04d-%02d-%02dT%02d:%02d:%02dZ\"",
        utc_time.tm_year + 1900,
        utc_time.tm_mon + 1,
        utc_time.tm_mday,
        utc_time.tm_hour,        
        utc_time.tm_min,
        utc_time.tm_sec 
    );  

    return b_write_ret;
}

static bool write_sht30(
    buf_info *b_info,
    const js_sht30_t *sht30
)
{
    if (b_info == NULL || sht30 == NULL) {
        return false;
    }
 
    bool b_write_ret;
 
    if (!sht30->present) {
        return append_to_buf(b_info, ",\"sht30\":null");
    }
 
    b_write_ret = append_to_buf(b_info, ",\"sht30\":{\"temperature_c\":");
    b_write_ret = write_fixed2(b_info, sht30->temperature_c);
    b_write_ret = append_to_buf(b_info, ",\"humidity_pct\":");
    b_write_ret = write_fixed2(b_info, sht30->humidity_pct);
    b_write_ret = append_to_buf(b_info, "}");
 
    return b_write_ret;
}
 
static bool write_pm(
    buf_info *b_info,
    const js_pm_t *pm
)
{
    if (b_info == NULL || pm == NULL) {
        return false;
    }
 
    bool b_write_ret;
 
    if (!pm->present) {
        return append_to_buf(b_info, ",\"pm\":null");
    }
 
    /* Grupo 1: massa CF1 (abre o objeto) */
    b_write_ret = append_to_buf(b_info,
        ",\"pm\":{\"pm1_0_cf1\":%" PRIu16 ",\"pm2_5_cf1\":%" PRIu16 ",\"pm10_cf1\":%" PRIu16,
        pm->pm1_0_cf1,
        pm->pm2_5_cf1,
        pm->pm10_cf1
    );
 
    /* Grupo 2: massa no ambiente */
    b_write_ret = append_to_buf(b_info,
        ",\"pm1_0_amb\":%" PRIu16 ",\"pm2_5_amb\":%" PRIu16 ",\"pm10_amb\":%" PRIu16,
        pm->pm1_0_amb,
        pm->pm2_5_amb,
        pm->pm10_amb
    );
 
    /* Grupo 3: contagens de partículas */
    b_write_ret = append_to_buf(b_info,
        ",\"cnt_0_3um\":%" PRIu16 ",\"cnt_0_5um\":%" PRIu16 ",\"cnt_1_0um\":%" PRIu16
        ",\"cnt_2_5um\":%" PRIu16 ",\"cnt_5_0um\":%" PRIu16 ",\"cnt_10um\":%" PRIu16,
        pm->cnt_0_3um,
        pm->cnt_0_5um,
        pm->cnt_1_0um,
        pm->cnt_2_5um,
        pm->cnt_5_0um,
        pm->cnt_10um
    );
 
    /* Grupo 4: versão e código de erro (fecha o objeto) */
    b_write_ret = append_to_buf(b_info,
        ",\"version\":%" PRIu8 ",\"error_code\":%" PRIu8 "}",
        pm->version,
        pm->error_code
    );
 
    return b_write_ret;
}
 
static bool write_camera(
    buf_info *b_info,
    const js_camera_t *camera
)
{
    if (b_info == NULL || camera == NULL) {
        return false;
    }
 
    bool b_write_ret;
    const char *state_text;
 
    switch (camera->state) {
        case JS_CAMERA_ABSENT:
            state_text = "absent";
            break;
        case JS_CAMERA_OK:
            state_text = "ok";
            break;
        case JS_CAMERA_ERROR:
        default:
            state_text = "error"; 
            break;
    }
 
    b_write_ret = append_to_buf(b_info, ",\"camera\":{\"state\":\"%s\"", state_text);
 
    if (camera->state == JS_CAMERA_OK) {
        b_write_ret = append_to_buf(b_info,
            ",\"width\":%" PRIu16 ",\"height\":%" PRIu16 ",\"jpeg_quality\":%" PRIu8 "}",
            camera->width,
            camera->height,
            camera->jpeg_quality
        );
    } else {
        b_write_ret = append_to_buf(b_info,
            ",\"width\":null,\"height\":null,\"jpeg_quality\":null}"
        );
    }
 
    return b_write_ret;
}

esp_err_t js_monitoring_serialize(
    const js_monitoring_t *in,
    char *buf,
    size_t buf_size,
    size_t *out_len
)
{
    if (out_len != NULL) {
        *out_len = 0;
    }
    if (buf != NULL && buf_size > 0) {
        buf[0] = '\0';
    }
 
    if (in == NULL || buf == NULL || buf_size == 0 || in->fw_version == NULL) {
        //esp_logx
        return ESP_ERR_INVALID_ARG;
    }
 
    buf_info b_info = {
        .buf = buf,
        .buf_cap = buf_size,
        .len_written = 0,
        .write_failed = false
    };
 
    bool b_write_ret;
 
    b_write_ret = append_to_buf(&b_info, "{");
    b_write_ret = write_timestamp(&b_info, in->timestamp_s);
    b_write_ret = append_to_buf(&b_info, ",\"fw_version\":\"%s\"", in->fw_version);
    b_write_ret = append_to_buf(&b_info,
        ",\"mac\":\"%02X:%02X:%02X:%02X:%02X:%02X\"",
        in->mac[0], in->mac[1], in->mac[2],
        in->mac[3], in->mac[4], in->mac[5]
    );
    b_write_ret = append_to_buf(&b_info,
        ",\"integral\":%d",
        (in->sht30.present && in->pm.present) ? 1 : 0
    );
    b_write_ret = write_sht30(&b_info, &in->sht30);
    b_write_ret = write_pm(&b_info, &in->pm);
    b_write_ret = write_memory(&b_info, in);
    b_write_ret = append_to_buf(&b_info, ",\"uptime_s\":%" PRIu32, in->uptime_s);
 
    if (in->rssi_present) {
        b_write_ret = append_to_buf(&b_info, ",\"rssi_dbm\":%" PRId16, in->rssi_dbm);
    } else {
        b_write_ret = append_to_buf(&b_info, ",\"rssi_dbm\":null");
    }
 
    b_write_ret = write_camera(&b_info, &in->camera);
    b_write_ret = append_to_buf(&b_info, "}");
 
    if (!b_write_ret) {
        //esp_logx
        return ESP_ERR_INVALID_SIZE;
    }
 
    if (out_len != NULL) {
        *out_len = b_info.len_written;
    }
    return ESP_OK;
}

/* STUB criad */
esp_err_t js_log_serialize(
    const js_log_t *in,
    char *buf,
    size_t buf_size,
    size_t *out_len
)
{   
    *out_len = 0; buf[0] = '\0';
    ESP_LOGI(tag, "{stub}: log serializado");
    return ESP_OK;
}