#include "monitoring_channel_test.h"
#include "monitoring_mqtt_channel.h"
#include "mqtt_service.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "mon_test";

/* Payload fixo dos testes. É um JSON curto, só para ter um conteúdo
 * reconhecível no assinante. O serializador definitivo ainda não existe. */
#define MON_TEST_PAYLOAD "{\"teste\":\"monitoring_channel\"}"

/* Sufixo do tópico do canal (o mesmo de monitoring_mqtt_channel.c). */
#define MON_TEST_TOPIC_SUFFIX "monitoring"

/* M1: quantidade de envios e pausa entre eles. */
#define MON_TEST_SENDS            20
#define MON_TEST_SEND_INTERVAL_MS 1000

/* Um retorno "na hora" deve levar menos que isto (M2 e M4). */
#define MON_TEST_IMMEDIATE_MS 100

/* M3: tempo para abrir o assinante antes dos envios. */
#define MON_TEST_M3_SUBSCRIBE_WAIT_MS 10000

/* M4: tempo máximo para o usuário parar o broker. */
#define MON_TEST_M4_STOP_WAIT_S 30

/* M5: duração total e instantes dos avisos de parar e religar o broker. */
#define MON_TEST_M5_DURATION_S  90
#define MON_TEST_M5_STOP_CUE_S  10
#define MON_TEST_M5_START_CUE_S 40

/* 1 = inclui os testes que pedem ação manual (M3, M4 e M5). */
#ifndef MON_TEST_MANUAL
#define MON_TEST_MANUAL 1
#endif

/* Número de valores do enum de retorno, para os contadores do M5.
 * MONITORING_NOT_CONFIRMED é o último valor do enum. */
#define MON_TEST_RESULT_COUNT (MONITORING_NOT_CONFIRMED + 1)

static int pass_count = 0;
static int fail_count = 0;

/***********************************************
* Auxiliares
*/
static void report(const char *name, bool b_ok, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

static void report(const char *name, bool b_ok, const char *fmt, ...)
{
    char msg[160];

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

static const char *result_name(monitoring_mqtt_channel_result_t result)
{
    switch (result) {
        case MONITORING_OK:                  return "MONITORING_OK";
        case MONITORING_INVALID_ARG:         return "MONITORING_INVALID_ARG";
        case MONITORING_CHANNEL_UNAVAILABLE: return "MONITORING_CHANNEL_UNAVAILABLE";
        case MONITORING_TOPIC_ERR:           return "MONITORING_TOPIC_ERR";
        case MONITORING_SEND_FAIL:           return "MONITORING_SEND_FAIL";
        case MONITORING_NOT_CONFIRMED:       return "MONITORING_NOT_CONFIRMED";
        default:                             return "DESCONHECIDO";
    }
}

/* Chama o canal e mede quanto tempo a chamada bloqueou, em microssegundos.
 * O send espera a confirmação, então o tempo inclui o publish e a espera. */
static monitoring_mqtt_channel_result_t send_timed(
    const char *payload,
    size_t payload_len,
    int64_t *elapsed_us
)
{
    int64_t start_us = esp_timer_get_time();
    monitoring_mqtt_channel_result_t result = monitoring_mqtt_channel_send(payload, payload_len);
    *elapsed_us = esp_timer_get_time() - start_us;
    return result;
}

static double us_to_ms(int64_t us)
{
    return (double)us / 1000.0;
}

/***********************************************
* Testes
*/

/* M1: envios seguidos com o broker no ar. Mede a latência da confirmação. */
static void test_envio_normal(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "M%d envio normal (%d envios)", num, MON_TEST_SENDS);

    int ok_count = 0;
    int64_t min_us = INT64_MAX;
    int64_t max_us = 0;
    int64_t sum_us = 0;

    for (int i = 1; i <= MON_TEST_SENDS; i++) {
        int64_t elapsed_us = 0;
        monitoring_mqtt_channel_result_t result = send_timed(
            MON_TEST_PAYLOAD, strlen(MON_TEST_PAYLOAD), &elapsed_us
        );

        if (result == MONITORING_OK) {
            ok_count++;
            sum_us += elapsed_us;
            if (elapsed_us < min_us) min_us = elapsed_us;
            if (elapsed_us > max_us) max_us = elapsed_us;
        } else {
            ESP_LOGW(TAG, "M%d envio %d: %s em %.1f ms",
                     num, i, result_name(result), us_to_ms(elapsed_us));
        }

        vTaskDelay(pdMS_TO_TICKS(MON_TEST_SEND_INTERVAL_MS));
    }

    if (ok_count == 0) {
        report(name, false, "nenhum envio confirmado");
        return;
    }

    report(name, ok_count == MON_TEST_SENDS,
           "OK %d de %d, latência min %.1f, média %.1f, máx %.1f ms",
           ok_count, MON_TEST_SENDS,
           us_to_ms(min_us), us_to_ms(sum_us / ok_count), us_to_ms(max_us));
}

/* M2: argumentos inválidos voltam na hora, sem publicar. */
static void test_argumentos(int num)
{
    char name[48];
    int64_t elapsed_us = 0;
    monitoring_mqtt_channel_result_t result;

    snprintf(name, sizeof(name), "M%d payload nulo", num);
    result = send_timed(NULL, 5, &elapsed_us);
    report(name,
           result == MONITORING_INVALID_ARG && elapsed_us < MON_TEST_IMMEDIATE_MS * 1000,
           "retorno %s, %.1f ms", result_name(result), us_to_ms(elapsed_us));

    snprintf(name, sizeof(name), "M%d payload de tamanho 0", num);
    result = send_timed(MON_TEST_PAYLOAD, 0, &elapsed_us);
    report(name,
           result == MONITORING_INVALID_ARG && elapsed_us < MON_TEST_IMMEDIATE_MS * 1000,
           "retorno %s, %.1f ms", result_name(result), us_to_ms(elapsed_us));
}

#if MON_TEST_MANUAL
/* M3: conteúdo e tópico. A conferência é no assinante, não no log da placa.
 * O teste só garante que os 3 envios foram confirmados. */
static void test_conteudo(int num)
{
    char name[48];
    char topic[128];
    snprintf(name, sizeof(name), "M%d conteúdo e tópico", num);
    snprintf(topic, sizeof(topic), "%s/%s/%s",
             CONFIG_MONITORING_MQTT_CHANNEL_TOPIC_PREFIX,
             CONFIG_MONITORING_MQTT_CHANNEL_CLIENT_ID,
             MON_TEST_TOPIC_SUFFIX);

    ESP_LOGW(TAG, ">>> M%d: ABRA O ASSINANTE: mosquitto_sub -t \"%s\" -v <<<", num, topic);
    ESP_LOGW(TAG, ">>> Os envios começam em %d s <<<", MON_TEST_M3_SUBSCRIBE_WAIT_MS / 1000);
    vTaskDelay(pdMS_TO_TICKS(MON_TEST_M3_SUBSCRIBE_WAIT_MS));

    int ok_count = 0;
    for (int n = 1; n <= 3; n++) {
        char payload[64];
        int len = snprintf(payload, sizeof(payload), "{\"teste\":\"conteudo\",\"n\":%d}", n);

        int64_t elapsed_us = 0;
        monitoring_mqtt_channel_result_t result = send_timed(payload, (size_t)len, &elapsed_us);
        if (result == MONITORING_OK) {
            ok_count++;
        } else {
            ESP_LOGW(TAG, "M%d envio %d: %s", num, n, result_name(result));
        }
        vTaskDelay(pdMS_TO_TICKS(MON_TEST_SEND_INTERVAL_MS));
    }

    report(name, ok_count == 3, "OK %d de 3", ok_count);
    ESP_LOGW(TAG, ">>> M%d: CONFIRA NO ASSINANTE 3 mensagens em \"%s\" com n=1, 2 e 3 <<<", num, topic);
}

/* M4: com o broker parado, o canal avisa na hora. */
static void test_broker_parado(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "M%d broker parado", num);

    if (!mqtt_service_is_connected()) {
        report(name, false, "já estava desconectado antes do teste");
        return;
    }

    ESP_LOGW(TAG, ">>> M%d: PARE O BROKER NOS PRÓXIMOS %d s <<<", num, MON_TEST_M4_STOP_WAIT_S);

    bool b_down = false;
    for (int i = 0; i < MON_TEST_M4_STOP_WAIT_S * 10; i++) {
        if (!mqtt_service_is_connected()) {
            b_down = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (!b_down) {
        report(name, false, "o broker não caiu em %d s", MON_TEST_M4_STOP_WAIT_S);
        return;
    }

    int64_t elapsed_us = 0;
    monitoring_mqtt_channel_result_t result = send_timed(
        MON_TEST_PAYLOAD, strlen(MON_TEST_PAYLOAD), &elapsed_us
    );
    report(name,
           result == MONITORING_CHANNEL_UNAVAILABLE && elapsed_us < MON_TEST_IMMEDIATE_MS * 1000,
           "retorno %s, %.1f ms", result_name(result), us_to_ms(elapsed_us));

    ESP_LOGW(TAG, ">>> RELIGUE O BROKER. Aguardando reconexão por até 60 s <<<");
    esp_err_t conn = mqtt_service_wait_connected(60000);
    ESP_LOGI(TAG, "reconexão: %s", esp_err_to_name(conn));
}

/* M5: um envio por segundo, com o broker caindo e voltando no meio.
 * Esperado: OK, depois falhas (CHANNEL_UNAVAILABLE ou NOT_CONFIRMED na
 * transição) e OK de novo depois da reconexão. */
static void test_queda_e_volta(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "M%d queda e volta do broker", num);

    if (!mqtt_service_is_connected()) {
        report(name, false, "já estava desconectado antes do teste");
        return;
    }

    int counts[MON_TEST_RESULT_COUNT] = {0};
    bool b_ok_before = false;
    bool b_fail_seen = false;
    bool b_ok_after = false;
    bool b_unexpected = false;
    bool b_stop_cue = false;
    bool b_start_cue = false;
    bool b_first = true;
    monitoring_mqtt_channel_result_t last = MONITORING_OK;

    ESP_LOGW(TAG, ">>> M%d: espere os avisos para parar e religar o broker <<<", num);

    int64_t start_us = esp_timer_get_time();
    while (true) {
        int elapsed_s = (int)((esp_timer_get_time() - start_us) / 1000000);
        if (elapsed_s >= MON_TEST_M5_DURATION_S) break;

        if (!b_stop_cue && elapsed_s >= MON_TEST_M5_STOP_CUE_S) {
            ESP_LOGW(TAG, ">>> M%d: PARE O BROKER AGORA <<<", num);
            b_stop_cue = true;
        }
        if (!b_start_cue && elapsed_s >= MON_TEST_M5_START_CUE_S) {
            ESP_LOGW(TAG, ">>> M%d: RELIGUE O BROKER AGORA <<<", num);
            b_start_cue = true;
        }

        int64_t elapsed_us = 0;
        monitoring_mqtt_channel_result_t result = send_timed(
            MON_TEST_PAYLOAD, strlen(MON_TEST_PAYLOAD), &elapsed_us
        );

        if ((int)result >= 0 && (int)result < MON_TEST_RESULT_COUNT) {
            counts[result]++;
        }

        if (b_first || result != last) {
            ESP_LOGI(TAG, "M%d t=%d s: %s (%.1f ms)",
                     num, elapsed_s, result_name(result), us_to_ms(elapsed_us));
        }

        if (result == MONITORING_OK) {
            if (b_fail_seen) {
                b_ok_after = true;
            } else {
                b_ok_before = true;
            }
        } else if (result == MONITORING_CHANNEL_UNAVAILABLE || result == MONITORING_NOT_CONFIRMED) {
            b_fail_seen = true;
        } else {
            b_unexpected = true;
        }

        last = result;
        b_first = false;
        vTaskDelay(pdMS_TO_TICKS(MON_TEST_SEND_INTERVAL_MS));
    }

    int others = counts[MONITORING_INVALID_ARG]
               + counts[MONITORING_TOPIC_ERR]
               + counts[MONITORING_SEND_FAIL];
    bool b_ok = b_ok_before && b_fail_seen && b_ok_after
             && last == MONITORING_OK && !b_unexpected;
    report(name, b_ok,
           "OK %d, UNAVAILABLE %d, NOT_CONFIRMED %d, outros %d, último %s",
           counts[MONITORING_OK],
           counts[MONITORING_CHANNEL_UNAVAILABLE],
           counts[MONITORING_NOT_CONFIRMED],
           others,
           result_name(last));
}
#endif

/***********************************************
* Execução
*/
void monitoring_channel_test_run(void)
{
    pass_count = 0;
    fail_count = 0;

    ESP_LOGI(TAG, "Aguardando conexão com o broker (até 30 s)");
    if (mqtt_service_wait_connected(30000) != ESP_OK) {
        ESP_LOGE(TAG, "Sem conexão com o broker: testes cancelados");
        return;
    }

    test_envio_normal(1);
    test_argumentos(2);
#if MON_TEST_MANUAL
    test_conteudo(3);
    test_broker_parado(4);
    test_queda_e_volta(5);
#endif

    ESP_LOGI(TAG, "MONITORING_TEST_RESULT: pass=%d fail=%d", pass_count, fail_count);
}