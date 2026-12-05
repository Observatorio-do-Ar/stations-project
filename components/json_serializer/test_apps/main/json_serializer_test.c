#include "json_serializer_test.h"
#include "json_serializer.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG = "js_test";

/* Saída esperada do payload completo montado por fill_full(). */
#define JS_TEST_GOLDEN_FULL \
    "{\"timestamp\":\"2026-12-01T18:15:00Z\"," \
    "\"fw_version\":\"0.1.0\"," \
    "\"mac\":\"AA:BB:CC:DD:EE:FF\"," \
    "\"integral\":1," \
    "\"sht30\":{\"temperature_c\":25.30,\"humidity_pct\":60.10}," \
    "\"pm\":{\"pm1_0_cf1\":13,\"pm2_5_cf1\":22,\"pm10_cf1\":28,\"pm1_0_amb\":13,\"pm2_5_amb\":22,\"pm10_amb\":28,\"cnt_0_3um\":0,\"cnt_0_5um\":0,\"cnt_1_0um\":0,\"cnt_2_5um\":0,\"cnt_5_0um\":0,\"cnt_10um\":0,\"version\":0,\"error_code\":0}," \
    "\"memory\":{\"internal\":{\"total\":380000,\"free\":177931,\"min_free\":170000,\"largest_free_block\":110000},\"spiram\":{\"total\":8388608,\"free\":7045000,\"min_free\":7000000,\"largest_free_block\":6900000}}," \
    "\"uptime_s\":12345," \
    "\"rssi_dbm\":-65," \
    "\"camera\":{\"state\":\"ok\",\"width\":1280,\"height\":720,\"jpeg_quality\":12}}"

static int pass_count = 0;
static int fail_count = 0;

/* Buffers fora da pilha da main_task. */
static char s_buf[JS_MONITORING_BUF_SIZE];
static uint8_t s_area[JS_MONITORING_BUF_SIZE + 16];

/***********************************************
* Contagem de alocações (JS11)
*
* O CMakeLists.txt desta pasta liga o linker com --wrap=malloc, calloc e
* realloc, então toda chamada vinda da libc (inclusive de dentro do printf)
* passa por estas funções. Só conta enquanto s_watch_task for a task atual.
*/
extern void *__real_malloc(size_t size);
extern void *__real_calloc(size_t count, size_t size);
extern void *__real_realloc(void *ptr, size_t size);

static volatile TaskHandle_t s_watch_task = NULL;
static volatile uint32_t s_alloc_calls = 0;

static void count_if_watched(void)
{
    if (s_watch_task != NULL && xTaskGetCurrentTaskHandle() == s_watch_task) {
        s_alloc_calls++;
    }
}

void *__wrap_malloc(size_t size)
{
    count_if_watched();
    return __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size)
{
    count_if_watched();
    return __real_calloc(count, size);
}

void *__wrap_realloc(void *ptr, size_t size)
{
    count_if_watched();
    return __real_realloc(ptr, size);
}

/***********************************************
* Auxiliares
*/
static void report(const char *name, bool b_ok, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

static void report(const char *name, bool b_ok, const char *fmt, ...)
{
    char msg[200];

    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    if (b_ok) {
        pass_count++;
        ESP_LOGI(TAG, "[PASS] %s | %s", name, msg);
    } else {
        fail_count++;
        ESP_LOGE(TAG, "[FAIL] %s | %s", name, msg);
    }
}

/* Entrada completa: todos os sensores presentes, com RSSI e câmera. */
static void fill_full(js_monitoring_t *in)
{
    memset(in, 0, sizeof(*in));
    in->timestamp_s = 1796148900;   /* 2026-12-01T18:15:00Z */
    in->fw_version = "0.1.0";
    const uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    memcpy(in->mac, mac, sizeof(mac));

    in->sht30 = (js_sht30_t){ .present = true, .temperature_c = 25.3f, .humidity_pct = 60.1f };
    in->pm = (js_pm_t){
        .present = true,
        .pm1_0_cf1 = 13, .pm2_5_cf1 = 22, .pm10_cf1 = 28,
        .pm1_0_amb = 13, .pm2_5_amb = 22, .pm10_amb = 28,
    };
    in->internal = (js_heap_t){ 380000, 177931, 170000, 110000 };
    in->spiram = (js_heap_t){ 8388608, 7045000, 7000000, 6900000 };
    in->uptime_s = 12345;
    in->rssi_present = true;
    in->rssi_dbm = -65;
    in->camera = (js_camera_t){ .state = JS_CAMERA_OK, .width = 1280, .height = 720, .jpeg_quality = 12 };
}

/* Entrada do pior caso: todos os campos no maior valor da pré-condição. */
static void fill_worst(js_monitoring_t *in)
{
    memset(in, 0, sizeof(*in));

    in->timestamp_s = JS_TIMESTAMP_MAX;
    in->fw_version = "12345678901234567890123456789012";   /* 32 caracteres */
    memset(in->mac, 0xFF, sizeof(in->mac));
    in->sht30 = (js_sht30_t){ .present = true, .temperature_c = -99999.99f, .humidity_pct = -99999.99f };
    in->pm = (js_pm_t){
        .present = true,
        .pm1_0_cf1 = 0xFFFF, .pm2_5_cf1 = 0xFFFF, .pm10_cf1 = 0xFFFF,
        .pm1_0_amb = 0xFFFF, .pm2_5_amb = 0xFFFF, .pm10_amb = 0xFFFF,
        .cnt_0_3um = 0xFFFF, .cnt_0_5um = 0xFFFF, .cnt_1_0um = 0xFFFF,
        .cnt_2_5um = 0xFFFF, .cnt_5_0um = 0xFFFF, .cnt_10um = 0xFFFF,
        .version = 0xFF, .error_code = 0xFF,
    };
    in->internal = (js_heap_t){ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
    in->spiram = (js_heap_t){ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
    in->uptime_s = UINT32_MAX;
    in->rssi_present = true;
    in->rssi_dbm = INT16_MIN;
    in->camera = (js_camera_t){ .state = JS_CAMERA_OK, .width = 0xFFFF, .height = 0xFFFF, .jpeg_quality = 0xFF };
}

static bool contains(const char *text, const char *part)
{
    return strstr(text, part) != NULL;
}

/***********************************************
* Testes
*/

/* JS1: payload completo, comparado com o texto esperado, caractere a caractere.
 * Também confirma na placa que o printf imprime float com %.2f (P23). */
static void test_completo(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d payload completo", num);

    js_monitoring_t in;
    fill_full(&in);
    size_t len = 999;

    esp_err_t esp_ret = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), &len);
    bool b_same = strcmp(s_buf, JS_TEST_GOLDEN_FULL) == 0;
    bool b_len = len == strlen(s_buf);

    report(name, esp_ret == ESP_OK && b_same && b_len,
           "retorno %s, igual ao esperado %s, %u caracteres",
           esp_err_to_name(esp_ret), b_same ? "sim" : "NÃO", (unsigned)len);
    if (!b_same) {
        ESP_LOGE(TAG, "obtido:   %s", s_buf);
        ESP_LOGE(TAG, "esperado: %s", JS_TEST_GOLDEN_FULL);
    }
}

/* JS2: sensor ausente vira null e o campo integral vira 0. */
static void test_sensores_ausentes(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d sensores ausentes", num);

    js_monitoring_t in;

    fill_full(&in);
    in.sht30.present = false;
    bool b_sht = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
              && contains(s_buf, "\"integral\":0,\"sht30\":null,\"pm\":{");

    fill_full(&in);
    in.pm.present = false;
    bool b_pm = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
             && contains(s_buf, "\"integral\":0,\"sht30\":{") && contains(s_buf, "\"pm\":null,");

    fill_full(&in);
    in.sht30.present = false;
    in.pm.present = false;
    bool b_none = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
               && contains(s_buf, "\"integral\":0,\"sht30\":null,\"pm\":null,");

    report(name, b_sht && b_pm && b_none,
           "sem SHT30 %s, sem PM %s, nenhum %s",
           b_sht ? "ok" : "ERRO", b_pm ? "ok" : "ERRO", b_none ? "ok" : "ERRO");
}

/* JS3: estados da câmera (C27). Só o estado ok leva números. */
static void test_camera(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d estados da câmera", num);

    js_monitoring_t in;

    fill_full(&in);
    in.camera = (js_camera_t){ .state = JS_CAMERA_ABSENT, .width = 999, .height = 999, .jpeg_quality = 9 };
    bool b_absent = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
                 && contains(s_buf, "\"camera\":{\"state\":\"absent\",\"width\":null,\"height\":null,\"jpeg_quality\":null}}");

    fill_full(&in);
    in.camera = (js_camera_t){ .state = JS_CAMERA_ERROR, .width = 640, .height = 480, .jpeg_quality = 10 };
    bool b_error = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
                && contains(s_buf, "\"camera\":{\"state\":\"error\",\"width\":null,\"height\":null,\"jpeg_quality\":null}}");

    fill_full(&in);
    bool b_ok = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
             && contains(s_buf, "\"camera\":{\"state\":\"ok\",\"width\":1280,\"height\":720,\"jpeg_quality\":12}}");

    /* Estado fora do enum é pré-condição (C9, C27): sai como error, sem números. */
    fill_full(&in);
    in.camera.state = (js_camera_state_t)99;
    bool b_invalid = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
                  && contains(s_buf, "\"camera\":{\"state\":\"error\",\"width\":null,\"height\":null,\"jpeg_quality\":null}}");

    report(name, b_absent && b_error && b_ok && b_invalid,
           "absent %s, error %s, ok %s, estado inválido sai como error %s",
           b_absent ? "ok" : "ERRO", b_error ? "ok" : "ERRO",
           b_ok ? "ok" : "ERRO", b_invalid ? "ok" : "ERRO");
}

/* JS4: RSSI ausente vira null, inclusive com o valor 0 presente. */
static void test_rssi(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d RSSI", num);

    js_monitoring_t in;

    fill_full(&in);
    in.rssi_present = false;
    in.rssi_dbm = -65;
    bool b_null = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
               && contains(s_buf, "\"rssi_dbm\":null,");

    fill_full(&in);
    in.rssi_dbm = 0;
    bool b_zero = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
               && contains(s_buf, "\"rssi_dbm\":0,");

    fill_full(&in);
    in.rssi_dbm = INT16_MIN;
    bool b_min = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
              && contains(s_buf, "\"rssi_dbm\":-32768,");

    report(name, b_null && b_zero && b_min, "ausente %s, zero %s, mínimo %s",
           b_null ? "ok" : "ERRO", b_zero ? "ok" : "ERRO", b_min ? "ok" : "ERRO");
}

/* JS5: números do SHT30 com %.2f (C10): arredondamento, sinal e limites da
 * pré-condição (C24). Na placa, confirma o float no printf da libc (P23). */
static void test_numeros(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d números do SHT30", num);

    static const struct {
        float value;
        const char *expected;
    } cases[] = {
        { 25.3f,       "25.30"     },
        { 60.126f,     "60.13"     },
        { 0.005f,      "0.00"      },   /* o float 0.005f vale 0.00499999989 */
        { -0.004f,     "-0.00"     },   /* aceito pela C10 */
        { -0.05f,      "-0.05"     },
        { -40.0f,      "-40.00"    },
        { 125.0f,      "125.00"    },
        { 0.0f,        "0.00"      },
        { 99999.99f,   "99999.99"  },
        { -99999.99f,  "-99999.99" },
    };
    const int count = (int)(sizeof(cases) / sizeof(cases[0]));

    int ok_count = 0;
    for (int idx = 0; idx < count; idx++) {
        js_monitoring_t in;
        char want[64];

        fill_full(&in);
        in.sht30.temperature_c = cases[idx].value;
        snprintf(want, sizeof(want), "\"temperature_c\":%s,", cases[idx].expected);

        bool b_case = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
                   && contains(s_buf, want);
        if (b_case) {
            ok_count++;
        } else {
            ESP_LOGE(TAG, "caso %d: esperado %s, obtido %s", idx, want, s_buf);
        }
    }

    report(name, ok_count == count, "%d de %d casos corretos", ok_count, count);
}

/* JS6: versão do firmware (C25, C30): o texto sai como veio; ponteiro nulo é recusado. */
static void test_versao(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d versão do firmware", num);

    js_monitoring_t in;

    fill_full(&in);
    in.fw_version = "v1.2.3-45-gabcdef0-dirty";
    bool b_normal = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
                 && contains(s_buf, "\"fw_version\":\"v1.2.3-45-gabcdef0-dirty\",");

    fill_full(&in);
    in.fw_version = "12345678901234567890123456789012";   /* 32 caracteres */
    bool b_max = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK
              && contains(s_buf, "\"fw_version\":\"12345678901234567890123456789012\",");

    fill_full(&in);
    in.fw_version = NULL;
    size_t len = 999;
    memset(s_buf, 'X', sizeof(s_buf));
    bool b_null = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), &len) == ESP_ERR_INVALID_ARG
               && len == 0 && s_buf[0] == '\0';

    report(name, b_normal && b_max && b_null,
           "normal %s, 32 caracteres %s, NULL recusado com saída vazia %s",
           b_normal ? "ok" : "ERRO", b_max ? "ok" : "ERRO", b_null ? "ok" : "ERRO");
}

/* JS7: conversão do instante para ISO 8601 UTC e tamanho do time_t (C26, P22). */
static void test_instante(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d instante", num);

    static const struct {
        int64_t seconds;
        const char *expected;
    } cases[] = {
        { 0LL,              "1970-01-01T00:00:00Z" },
        { 951825600LL,      "2000-02-29T12:00:00Z" },   /* ano bissexto */
        { 1796148900LL,     "2026-12-01T18:15:00Z" },
        { 2147483648LL,     "2038-01-19T03:14:08Z" },   /* primeiro segundo além de 32 bits */
        { JS_TIMESTAMP_MAX, "9999-12-31T23:59:59Z" },
    };
    const int count = (int)(sizeof(cases) / sizeof(cases[0]));

    int ok_count = 0;
    for (int idx = 0; idx < count; idx++) {
        js_monitoring_t in;
        char want[64];

        fill_full(&in);
        in.timestamp_s = cases[idx].seconds;
        esp_err_t esp_ret = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL);

        snprintf(want, sizeof(want), "{\"timestamp\":\"%s\",", cases[idx].expected);
        bool b_case = esp_ret == ESP_OK && strncmp(s_buf, want, strlen(want)) == 0;
        if (b_case) {
            ok_count++;
        } else {
            ESP_LOGE(TAG, "caso %d (%lld): retorno %s, obtido %s",
                     idx, (long long)cases[idx].seconds, esp_err_to_name(esp_ret), s_buf);
        }
    }

    report(name, ok_count == count && sizeof(time_t) >= 8,
           "%d de %d casos corretos, sizeof(time_t) = %u", ok_count, count,
           (unsigned)sizeof(time_t));
}

/* JS8: buffer pequeno. Para todo tamanho abaixo do necessário o retorno é
 * INVALID_SIZE, o texto fica vazio, *out_len vale 0 e nada além do buffer é escrito. */
static void test_buffer_pequeno(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d buffer pequeno", num);

    js_monitoring_t in;
    fill_full(&in);

    size_t full_len = 0;
    if (js_monitoring_serialize(&in, s_buf, sizeof(s_buf), &full_len) != ESP_OK) {
        report(name, false, "payload completo não foi gerado");
        return;
    }

    int bad_sizes = 0;

    for (size_t size = 1; size <= full_len; size++) {
        memset(s_area, 0xA5, sizeof(s_area));
        size_t len = 999;
        esp_err_t esp_ret = js_monitoring_serialize(&in, (char *)s_area, size, &len);

        bool b_canary = true;
        for (size_t idx = size; idx < sizeof(s_area); idx++) {
            if (s_area[idx] != 0xA5) {
                b_canary = false;
                break;
            }
        }
        if (esp_ret != ESP_ERR_INVALID_SIZE || s_area[0] != '\0' || len != 0 || !b_canary) {
            bad_sizes++;
        }
    }

    memset(s_area, 0xA5, sizeof(s_area));
    size_t len_ok = 0;
    esp_err_t ret_exact = js_monitoring_serialize(&in, (char *)s_area, full_len + 1, &len_ok);
    bool b_exact = ret_exact == ESP_OK && len_ok == full_len && s_area[full_len] == '\0'
                && s_area[full_len + 1] == 0xA5;

    report(name, bad_sizes == 0 && b_exact,
           "tamanhos 1 a %u: %d com falha; tamanho %u (exato com terminador): %s",
           (unsigned)full_len, bad_sizes, (unsigned)(full_len + 1), b_exact ? "ok" : "ERRO");
}

/* JS9: argumentos inválidos (C29): INVALID_ARG, *out_len 0 e buffer vazio. */
static void test_argumentos(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d argumentos inválidos", num);

    js_monitoring_t in;
    fill_full(&in);
    size_t len;

    memset(s_buf, 'X', sizeof(s_buf));
    len = 999;
    bool b_in = js_monitoring_serialize(NULL, s_buf, sizeof(s_buf), &len) == ESP_ERR_INVALID_ARG
             && len == 0 && s_buf[0] == '\0';

    len = 999;
    bool b_buf = js_monitoring_serialize(&in, NULL, sizeof(s_buf), &len) == ESP_ERR_INVALID_ARG
              && len == 0;

    memset(s_buf, 'X', sizeof(s_buf));
    len = 999;
    bool b_size = js_monitoring_serialize(&in, s_buf, 0, &len) == ESP_ERR_INVALID_ARG
               && len == 0 && s_buf[0] == 'X';   /* sem posição para o terminador */

    bool b_len = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), NULL) == ESP_OK;

    bool b_all_null = js_monitoring_serialize(NULL, NULL, 0, NULL) == ESP_ERR_INVALID_ARG;

    report(name, b_in && b_buf && b_size && b_len && b_all_null,
           "entrada NULL %s, buffer NULL %s, tamanho 0 %s, out_len NULL aceito %s, tudo NULL %s",
           b_in ? "ok" : "ERRO", b_buf ? "ok" : "ERRO", b_size ? "ok" : "ERRO",
           b_len ? "ok" : "ERRO", b_all_null ? "ok" : "ERRO");
}

/* JS10: pior caso. Todos os campos no maior valor da pré-condição. O payload
 * precisa caber em JS_MONITORING_MAX_LEN, que é o tamanho do slot da NVM. */
static void test_pior_caso(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d pior caso de tamanho", num);

    js_monitoring_t in;
    fill_worst(&in);

    size_t len = 0;
    esp_err_t esp_ret = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), &len);

    report(name, esp_ret == ESP_OK && len <= JS_MONITORING_MAX_LEN,
           "retorno %s, %u caracteres (limite %d)",
           esp_err_to_name(esp_ret), (unsigned)len, JS_MONITORING_MAX_LEN);
}

/* JS11: medições na placa do serializador no pior caso: alocações dentro do
 * printf (C15 diz "sem alocação dinâmica"), pilha usada e tempo por chamada.
 * Roda numa task própria de 4096 bytes, para a pilha medida ser só a dela. */
#define JS11_TASK_STACK   4096
#define JS11_CALLS        200
#define JS11_MIN_FREE_STACK 512

typedef struct {
    bool     b_done;
    bool     b_control_ok;      /* o wrap de malloc está ativo */
    esp_err_t esp_ret;
    uint32_t alloc_calls;       /* chamadas de malloc/calloc/realloc dentro do serializador */
    bool     b_heap_same;
    size_t   free_internal_delta;
    size_t   free_spiram_delta;
    uint32_t stack_before;      /* bytes livres no mínimo, antes de serializar */
    uint32_t stack_after;       /* bytes livres no mínimo, depois de serializar */
    int64_t  total_us;
} js11_result_t;

static js11_result_t s_js11;
static TaskHandle_t s_js11_waiter = NULL;

static void js11_task(void *arg)
{
    (void)arg;
    static js_monitoring_t in;
    size_t len = 0;

    fill_worst(&in);

    /* Controle: uma alocação de propósito precisa ser contada. Sem isso, "0
     * chamadas" não provaria nada. */
    s_alloc_calls = 0;
    s_watch_task = xTaskGetCurrentTaskHandle();
    void *volatile probe = malloc(8);
    free(probe);
    s_watch_task = NULL;
    s_js11.b_control_ok = (s_alloc_calls == 1);

    /* Uma chamada para medir a pilha (mínimo livre antes e depois). */
    s_js11.stack_before = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
    s_js11.esp_ret = js_monitoring_serialize(&in, s_buf, sizeof(s_buf), &len);
    s_js11.stack_after = (uint32_t)uxTaskGetStackHighWaterMark(NULL);

    /* Várias chamadas: contar alocações, comparar o heap e medir o tempo. */
    size_t int_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t ram_before = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

    s_alloc_calls = 0;
    s_watch_task = xTaskGetCurrentTaskHandle();
    int64_t t0 = esp_timer_get_time();
    for (int idx = 0; idx < JS11_CALLS; idx++) {
        if (js_monitoring_serialize(&in, s_buf, sizeof(s_buf), &len) != ESP_OK) {
            s_js11.esp_ret = ESP_FAIL;
        }
    }
    int64_t t1 = esp_timer_get_time();
    s_watch_task = NULL;

    size_t int_after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t ram_after = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

    s_js11.alloc_calls = s_alloc_calls;
    s_js11.total_us = t1 - t0;
    s_js11.free_internal_delta = int_before > int_after ? int_before - int_after : int_after - int_before;
    s_js11.free_spiram_delta = ram_before > ram_after ? ram_before - ram_after : ram_after - ram_before;
    s_js11.b_heap_same = (int_before == int_after) && (ram_before == ram_after);
    s_js11.b_done = true;

    xTaskNotifyGive(s_js11_waiter);
    vTaskDelete(NULL);
}

static void test_medicoes(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "JS%d alocações, pilha e tempo", num);

    memset(&s_js11, 0, sizeof(s_js11));
    s_js11_waiter = xTaskGetCurrentTaskHandle();

    if (xTaskCreate(js11_task, "js11", JS11_TASK_STACK, NULL, 5, NULL) != pdPASS) {
        report(name, false, "não foi possível criar a task de medição");
        return;
    }
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    uint32_t used_extra = s_js11.stack_before > s_js11.stack_after
                        ? s_js11.stack_before - s_js11.stack_after : 0;
    uint32_t us_x10 = (uint32_t)((s_js11.total_us * 10) / JS11_CALLS);

    bool b_ok = s_js11.b_done
             && s_js11.esp_ret == ESP_OK
             && s_js11.b_control_ok
             && s_js11.alloc_calls == 0
             && s_js11.b_heap_same
             && s_js11.stack_after >= JS11_MIN_FREE_STACK;

    report(name, b_ok,
           "controle do wrap %s, alocações %u, heap igual %s, pilha: serializador usou %u bytes (livre mínimo %u de %u), tempo %u.%u us por chamada (%d chamadas)",
           s_js11.b_control_ok ? "ok" : "ERRO", (unsigned)s_js11.alloc_calls,
           s_js11.b_heap_same ? "sim" : "NÃO",
           (unsigned)used_extra, (unsigned)s_js11.stack_after, (unsigned)JS11_TASK_STACK,
           (unsigned)(us_x10 / 10), (unsigned)(us_x10 % 10), JS11_CALLS);
}

/***********************************************
* Execução
*/
void json_serializer_test_run(void)
{
    pass_count = 0;
    fail_count = 0;

    test_completo(1);
    test_sensores_ausentes(2);
    test_camera(3);
    test_rssi(4);
    test_numeros(5);
    test_versao(6);
    test_instante(7);
    test_buffer_pequeno(8);
    test_argumentos(9);
    test_pior_caso(10);
    test_medicoes(11);

    ESP_LOGI(TAG, "JSON_SERIALIZER_TEST_RESULT: pass=%d fail=%d", pass_count, fail_count);
}