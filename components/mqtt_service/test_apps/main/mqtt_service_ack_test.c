#include "mqtt_service_ack_test.h"
#include "mqtt_service.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "ack_test";

/* Tópico e payload usados nos envios de teste. Troque o tópico se o broker
 * só aceitar publicação em tópicos específicos. */
#define ACK_TEST_TOPIC   "teste/mqtt_service/ack"
#define ACK_TEST_PAYLOAD "ack_test"

/* Id que ninguém publicou: serve para esperar algo que nunca é confirmado. */
#define ACK_TEST_NEVER_ID 60000

/* Tolerância, em ms, ao medir um prazo (granularidade do tick + sono). */
#define ACK_TEST_TIMEOUT_TOLERANCE_MS 100

/* 1 = inclui os testes que pedem ação manual (6 e 7). */
#ifndef ACK_TEST_MANUAL
#define ACK_TEST_MANUAL 1
#endif

static int pass_count = 0;
static int fail_count = 0;

/***********************************************
* Auxiliares
*/
static void report(const char *name, bool b_ok, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

static void report(const char *name, bool b_ok, const char *fmt, ...)
{
    char msg[112];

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

static unsigned ms_since(TickType_t start)
{
    return (unsigned)((xTaskGetTickCount() - start) * portTICK_PERIOD_MS);
}

static esp_err_t publish_one(uint8_t qos, int *msg_id)
{
    return mqtt_service_publish_tracked(
        ACK_TEST_TOPIC,
        ACK_TEST_PAYLOAD,
        strlen(ACK_TEST_PAYLOAD),
        qos,
        false,
        msg_id
    );
}

/***********************************************
* Testes
*/

/* T1 e T2: publica e espera a confirmação. */
static void test_confirmacao(int num, uint8_t qos)
{
    char name[48];
    snprintf(name, sizeof(name), "T%d confirmação QoS %u", num, (unsigned)qos);

    int id = -1;
    esp_err_t ret = publish_one(qos, &id);
    if (ret != ESP_OK || id <= 0) {
        report(name, false, "publish_tracked: %s, id=%d", esp_err_to_name(ret), id);
        return;
    }

    TickType_t start = xTaskGetTickCount();
    ret = mqtt_service_wait_ack(id, 5000);
    report(name, ret == ESP_OK, "id=%d, wait_ack: %s, %u ms", id, esp_err_to_name(ret), ms_since(start));
}

/* T3: a confirmação vale uma vez só. */
static void test_consumo_unico(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "T%d consumo único", num);

    int id = -1;
    esp_err_t ret = publish_one(1, &id);
    if (ret != ESP_OK || id <= 0) {
        report(name, false, "publish_tracked: %s, id=%d", esp_err_to_name(ret), id);
        return;
    }

    ret = mqtt_service_wait_ack(id, 5000);
    if (ret != ESP_OK) {
        report(name, false, "primeira espera: %s", esp_err_to_name(ret));
        return;
    }

    ret = mqtt_service_wait_ack(id, 500);
    report(name, ret == ESP_ERR_TIMEOUT, "id=%d, segunda espera: %s", id, esp_err_to_name(ret));
}

/* T4: ids inválidos voltam na hora. */
static void test_id_invalido(int num)
{
    const int ids[] = {-1, 0};

    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        char name[48];
        snprintf(name, sizeof(name), "T%d id inválido (%d)", num, ids[i]);

        TickType_t start = xTaskGetTickCount();
        esp_err_t ret = mqtt_service_wait_ack(ids[i], 1000);
        unsigned ms = ms_since(start);

        report(name, ret == ESP_ERR_INVALID_ARG && ms < ACK_TEST_TIMEOUT_TOLERANCE_MS,
               "wait_ack: %s, %u ms", esp_err_to_name(ret), ms);
    }
}

/* T5: prazo de 2000 ms para um id que ninguém confirma. */
static void test_timeout(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "T%d timeout de 2000 ms", num);

    TickType_t start = xTaskGetTickCount();
    esp_err_t ret = mqtt_service_wait_ack(ACK_TEST_NEVER_ID, 2000);
    unsigned ms = ms_since(start);

    bool b_ok = (ret == ESP_ERR_TIMEOUT)
             && ms >= 2000
             && ms <= 2000 + ACK_TEST_TIMEOUT_TOLERANCE_MS;
    report(name, b_ok, "wait_ack: %s, %u ms", esp_err_to_name(ret), ms);
}

#if ACK_TEST_MANUAL
/* T6: a conexão cai durante a espera. Pare o broker ou derrube a rede. */
static void test_queda_durante_espera(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "T%d queda durante a espera", num);

    if (!mqtt_service_is_connected()) {
        report(name, false, "já estava desconectado antes do teste");
        return;
    }

    ESP_LOGW(TAG, ">>> T%d: PARE O BROKER (ou derrube a rede) NOS PRÓXIMOS 10 s <<<", num);

    TickType_t start = xTaskGetTickCount();
    esp_err_t ret = mqtt_service_wait_ack(ACK_TEST_NEVER_ID, 10000);
    unsigned ms = ms_since(start);

    if (ret == ESP_ERR_TIMEOUT) {
        report(name, false, "wait_ack: TIMEOUT em %u ms (a conexão não caiu a tempo)", ms);
        return;
    }
    report(name, ret == ESP_ERR_INVALID_STATE && ms < 10000,
           "wait_ack: %s, %u ms", esp_err_to_name(ret), ms);
}

/* T7: publish_tracked sem conexão. Roda logo depois do T6. */
static void test_publish_desconectado(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "T%d publish_tracked desconectado", num);

    if (mqtt_service_is_connected()) {
        ESP_LOGW(TAG, "T%d ignorado: o cliente reconectou antes do teste", num);
        return;
    }

    int id = 12345;   /* valor que não é -1, para provar que a função grava -1 */
    esp_err_t ret = publish_one(1, &id);
    report(name, ret == ESP_ERR_INVALID_STATE && id == -1,
           "publish_tracked: %s, id=%d", esp_err_to_name(ret), id);

    ESP_LOGW(TAG, ">>> RELIGUE O BROKER. Aguardando reconexão por até 60 s <<<");
    esp_err_t conn = mqtt_service_wait_connected(60000);
    ESP_LOGI(TAG, "reconexão: %s", esp_err_to_name(conn));
}
#endif

/* T8: dois envios em voo, esperados na ordem inversa. */
static void test_dois_em_voo(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "T%d dois em voo", num);

    int id_a = -1;
    int id_b = -1;

    esp_err_t ret_a = publish_one(2, &id_a);
    esp_err_t ret_b = publish_one(1, &id_b);
    if (ret_a != ESP_OK || ret_b != ESP_OK || id_a <= 0 || id_b <= 0 || id_a == id_b) {
        report(name, false, "publish A: %s id=%d, publish B: %s id=%d",
               esp_err_to_name(ret_a), id_a, esp_err_to_name(ret_b), id_b);
        return;
    }

    esp_err_t wait_b = mqtt_service_wait_ack(id_b, 5000);
    esp_err_t wait_a = mqtt_service_wait_ack(id_a, 5000);
    report(name, wait_a == ESP_OK && wait_b == ESP_OK,
           "A (id=%d): %s, B (id=%d): %s",
           id_a, esp_err_to_name(wait_a), id_b, esp_err_to_name(wait_b));
}

/* T9: argumentos inválidos no publish_tracked. */
static void test_argumentos(int num)
{
    char name[48];

    snprintf(name, sizeof(name), "T%d ret_msg_id nulo", num);
    esp_err_t ret = publish_one(1, NULL);
    report(name, ret == ESP_ERR_INVALID_ARG, "publish_tracked: %s", esp_err_to_name(ret));

    snprintf(name, sizeof(name), "T%d QoS 0 recusado", num);
    int id = 12345;
    ret = publish_one(0, &id);
    report(name, ret == ESP_ERR_INVALID_ARG && id == -1,
           "publish_tracked: %s, id=%d", esp_err_to_name(ret), id);
}

/***********************************************
* Execução
*/
void mqtt_service_ack_test_run(void)
{
    pass_count = 0;
    fail_count = 0;

    ESP_LOGI(TAG, "Aguardando conexão com o broker (até 30 s)");
    if (mqtt_service_wait_connected(30000) != ESP_OK) {
        ESP_LOGE(TAG, "Sem conexão com o broker: testes cancelados");
        return;
    }

    test_confirmacao(1, 1);
    test_confirmacao(2, 2);
    test_consumo_unico(3);
    test_id_invalido(4);
    test_timeout(5);
#if ACK_TEST_MANUAL
    test_queda_durante_espera(6);
    test_publish_desconectado(7);
#endif
    test_dois_em_voo(8);
    test_argumentos(9);

    ESP_LOGI(TAG, "ACK_TEST_RESULT: pass=%d fail=%d", pass_count, fail_count);
}
