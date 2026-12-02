#include "pm_d7_test.h"
#include "d7_component.h"
#include "driver/uart.h"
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

static const char *TAG = "pm_d7_test";

/* Prazo de leitura usado nos testes. */
#define PM_D7_TEST_TIMEOUT_MS 3000

/* PM3: quantidade de leituras e pausa entre elas. */
#define PM_D7_TEST_READS       10
#define PM_D7_TEST_INTERVAL_MS 1000

/* Uma leitura normal leva no máximo um quadro perdido mais o próximo
 * (o sensor envia ~1 quadro por segundo). Acima disso, algo está errado. */
#define PM_D7_TEST_MAX_LATENCY_MS 2500

/* PM1: um retorno "na hora" deve levar menos que isto. */
#define PM_D7_TEST_IMMEDIATE_MS 50

/* PM4: tempo parado para o buffer de RX encher, mínimo de bytes esperado
 * nesse tempo e máximo aceitável depois da leitura (sem acúmulo de quadros). */
#define PM_D7_TEST_IDLE_MS         10000
#define PM_D7_TEST_MIN_BUFFERED    200
#define PM_D7_TEST_MAX_LEFTOVER    64

/* PM5: leituras da linha de base, duração do estímulo e aumento mínimo de
 * PM2.5 (CF1) esperado, em µg/m³. */
#define PM_D7_TEST_BASE_READS      3
#define PM_D7_TEST_STIMULUS_S      20
#define PM_D7_TEST_STIMULUS_DELTA  10

/* PM6: tempo para o usuário desconectar e reconectar o fio, em ms. */
#define PM_D7_TEST_CABLE_WAIT_MS   15000

/* 1 = inclui os testes que pedem ação manual (PM5 e PM6). */
#ifndef PM_D7_TEST_MANUAL
#define PM_D7_TEST_MANUAL 1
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

static double us_to_ms(int64_t us)
{
    return (double)us / 1000.0;
}

/* Chama o pm_d7_read e mede quanto tempo a chamada bloqueou, em µs. */
static esp_err_t read_timed(pm_d7_data_t *out, uint32_t timeout_ms, int64_t *elapsed_us)
{
    int64_t start_us = esp_timer_get_time();
    esp_err_t esp_ret = pm_d7_read(out, timeout_ms);
    *elapsed_us = esp_timer_get_time() - start_us;
    return esp_ret;
}

static void log_data(const char *label, const pm_d7_data_t *d)
{
    ESP_LOGI(TAG,
             "%s: CF1 %u/%u/%u, amb %u/%u/%u, cnt %u/%u/%u/%u/%u/%u, versao %u, erro %u",
             label,
             d->pm1_0_cf1, d->pm2_5_cf1, d->pm10_cf1,
             d->pm1_0_amb, d->pm2_5_amb, d->pm10_amb,
             d->cnt_0_3um, d->cnt_0_5um, d->cnt_1_0um,
             d->cnt_2_5um, d->cnt_5_0um, d->cnt_10um,
             d->version, d->error_code);
}

/* PM1.0 <= PM2.5 <= PM10: as classes são cumulativas, então o valor de uma
 * classe maior nunca pode ser menor que o de uma classe menor. */
static bool is_coherent(const pm_d7_data_t *d)
{
    return d->pm1_0_cf1 <= d->pm2_5_cf1 && d->pm2_5_cf1 <= d->pm10_cf1;
}

static size_t rx_buffered(void)
{
    size_t len = 0;
    if (uart_get_buffered_data_len((uart_port_t)CONFIG_D7_UART_BUS_PORT, &len) != ESP_OK) {
        return (size_t)-1;
    }
    return len;
}

/***********************************************
* Testes
*/

/* PM1: estado e argumentos. Deve rodar antes de qualquer pm_d7_init. */
static void test_estado_e_argumentos(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "PM%d estado e argumentos", num);

    pm_d7_data_t out;
    memset(&out, 0, sizeof(out));
    int64_t elapsed_us = 0;

    esp_err_t ret_no_init = read_timed(&out, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);
    esp_err_t ret_null = pm_d7_read(NULL, PM_D7_TEST_TIMEOUT_MS);
    esp_err_t ret_init = pm_d7_init();
    esp_err_t ret_zero = read_timed(&out, 0, &elapsed_us);
    bool b_zero_fast = us_to_ms(elapsed_us) < PM_D7_TEST_IMMEDIATE_MS;

    bool b_ok = ret_no_init == ESP_ERR_INVALID_STATE
             && ret_null == ESP_ERR_INVALID_ARG
             && ret_init == ESP_OK
             && ret_zero == ESP_ERR_TIMEOUT
             && b_zero_fast;
    report(name, b_ok,
           "sem init %s, NULL %s, init %s, prazo 0: %s em %.1f ms",
           esp_err_to_name(ret_no_init), esp_err_to_name(ret_null),
           esp_err_to_name(ret_init), esp_err_to_name(ret_zero),
           us_to_ms(elapsed_us));
}

/* PM2: init e deinit repetidos. */
static void test_init_deinit(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "PM%d init e deinit repetidos", num);

    pm_d7_data_t out;
    esp_err_t ret_init2 = pm_d7_init();           /* já inicializado: OK */
    esp_err_t ret_deinit = pm_d7_deinit();
    esp_err_t ret_deinit2 = pm_d7_deinit();       /* já parado: OK */
    esp_err_t ret_read = pm_d7_read(&out, 100);   /* parado: INVALID_STATE */
    esp_err_t ret_init3 = pm_d7_init();           /* volta a funcionar */

    bool b_ok = ret_init2 == ESP_OK
             && ret_deinit == ESP_OK
             && ret_deinit2 == ESP_OK
             && ret_read == ESP_ERR_INVALID_STATE
             && ret_init3 == ESP_OK;
    report(name, b_ok,
           "init2 %s, deinit %s, deinit2 %s, read parado %s, init3 %s",
           esp_err_to_name(ret_init2), esp_err_to_name(ret_deinit),
           esp_err_to_name(ret_deinit2), esp_err_to_name(ret_read),
           esp_err_to_name(ret_init3));
}

/* PM3: leituras seguidas. Confere retorno, coerência e latência. */
static void test_leitura_normal(int num)
{
    char name[56];
    snprintf(name, sizeof(name), "PM%d leitura normal (%d leituras)", num, PM_D7_TEST_READS);

    int ok_count = 0;
    int coherent_count = 0;
    int64_t sum_us = 0;
    int64_t max_us = 0;
    int64_t min_us = INT64_MAX;
    esp_err_t last_err = ESP_OK;

    for (int idx = 0; idx < PM_D7_TEST_READS; idx++) {
        pm_d7_data_t out;
        memset(&out, 0, sizeof(out));
        int64_t elapsed_us = 0;
        esp_err_t esp_ret = read_timed(&out, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);

        if (esp_ret == ESP_OK) {
            ok_count++;
            if (is_coherent(&out)) coherent_count++;
            if (idx == 0) log_data("PM3 primeira leitura", &out);
        } else {
            last_err = esp_ret;
        }
        sum_us += elapsed_us;
        if (elapsed_us > max_us) max_us = elapsed_us;
        if (elapsed_us < min_us) min_us = elapsed_us;

        vTaskDelay(pdMS_TO_TICKS(PM_D7_TEST_INTERVAL_MS));
    }

    bool b_ok = ok_count == PM_D7_TEST_READS
             && coherent_count == PM_D7_TEST_READS
             && us_to_ms(max_us) <= PM_D7_TEST_MAX_LATENCY_MS;
    report(name, b_ok,
           "OK %d/%d, coerentes %d, latência mín %.0f / média %.0f / máx %.0f ms, último erro %s",
           ok_count, PM_D7_TEST_READS, coherent_count,
           us_to_ms(min_us), us_to_ms(sum_us) / PM_D7_TEST_READS, us_to_ms(max_us),
           esp_err_to_name(last_err));
}

/* PM4: o buffer de RX acumula quadros antigos enquanto ninguém lê, e o
 * pm_d7_read precisa descartá-los. Sem isso, a leitura devolveria um quadro
 * de até ~64 s atrás (FF-01-04). */
static void test_buffer_descartado(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "PM%d descarta quadros antigos", num);

    pm_d7_data_t out;
    int64_t elapsed_us = 0;

    (void)read_timed(&out, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);   /* alinha */
    vTaskDelay(pdMS_TO_TICKS(PM_D7_TEST_IDLE_MS));

    size_t before = rx_buffered();
    esp_err_t esp_ret = read_timed(&out, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);
    size_t after = rx_buffered();

    bool b_ok = esp_ret == ESP_OK
             && before != (size_t)-1 && before >= PM_D7_TEST_MIN_BUFFERED
             && after != (size_t)-1 && after <= PM_D7_TEST_MAX_LEFTOVER;
    report(name, b_ok,
           "após %d s parado: %u bytes no buffer (mín %d); depois da leitura (%s, %.0f ms): %u bytes (máx %d)",
           PM_D7_TEST_IDLE_MS / 1000, (unsigned)before, PM_D7_TEST_MIN_BUFFERED,
           esp_err_to_name(esp_ret), us_to_ms(elapsed_us),
           (unsigned)after, PM_D7_TEST_MAX_LEFTOVER);
}

#if PM_D7_TEST_MANUAL
/* PM5: resposta do sensor a um estímulo. Mede a linha de base, avisa o usuário
 * e lê sem parar durante o estímulo, registrando cada leitura para mostrar a
 * curva de resposta. Passa se o pico de PM2.5 (CF1) superar a base pelo
 * mínimo. Este teste mostra que o sensor reage ao ambiente em tempo real; a
 * garantia de que o read não devolve quadro velho é do PM4. */
static void test_resposta_estimulo(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "PM%d resposta ao estímulo", num);

    uint32_t base_sum = 0;
    int base_n = 0;
    for (int idx = 0; idx < PM_D7_TEST_BASE_READS; idx++) {
        pm_d7_data_t d;
        int64_t elapsed_us = 0;
        if (read_timed(&d, PM_D7_TEST_TIMEOUT_MS, &elapsed_us) == ESP_OK) {
            base_sum += d.pm2_5_cf1;
            base_n++;
        }
    }
    if (base_n == 0) {
        report(name, false, "sem leitura para a linha de base");
        return;
    }
    uint32_t base = base_sum / base_n;

    ESP_LOGW(TAG, ">>> PM%d: linha de base PM2.5 = %u. APLIQUE O ESTÍMULO agora no sensor <<<",
             num, (unsigned)base);
    ESP_LOGW(TAG, ">>> PM%d: fumaça (incenso ou palito de fósforo apagado), aerossol ou talco, "
             "perto da entrada de ar, por %d s <<<", num, PM_D7_TEST_STIMULUS_S);

    int64_t start_us = esp_timer_get_time();
    uint16_t peak = 0;
    int ok_count = 0;
    while ((esp_timer_get_time() - start_us) < (int64_t)PM_D7_TEST_STIMULUS_S * 1000000) {
        pm_d7_data_t d;
        int64_t elapsed_us = 0;
        esp_err_t esp_ret = read_timed(&d, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);
        int t_s = (int)((esp_timer_get_time() - start_us) / 1000000);
        if (esp_ret == ESP_OK) {
            ok_count++;
            if (d.pm2_5_cf1 > peak) peak = d.pm2_5_cf1;
            ESP_LOGI(TAG, "PM%d t=%d s: CF1 %u/%u/%u", num, t_s,
                     d.pm1_0_cf1, d.pm2_5_cf1, d.pm10_cf1);
        } else {
            ESP_LOGW(TAG, "PM%d t=%d s: leitura falhou (%s)", num, t_s, esp_err_to_name(esp_ret));
        }
    }

    bool b_ok = ok_count > 0 && peak >= base + PM_D7_TEST_STIMULUS_DELTA;
    report(name, b_ok,
           "PM2.5 CF1: base %u, pico %u (mínimo +%d), %d leituras OK",
           (unsigned)base, peak, PM_D7_TEST_STIMULUS_DELTA, ok_count);
}

/* PM6: sensor desconectado. Sem bytes na UART, o read deve devolver TIMEOUT
 * perto do prazo, sem escrever na struct, e voltar a funcionar ao reconectar. */
static void test_sensor_desconectado(int num)
{
    char name[48];
    snprintf(name, sizeof(name), "PM%d sensor desconectado", num);

    pm_d7_data_t out;
    memset(&out, 0, sizeof(out));
    out.pm1_0_cf1 = 0xFFFF;   /* sentinela: não pode ser alterada em falha */
    int64_t elapsed_us = 0;

    ESP_LOGW(TAG, ">>> PM%d: DESCONECTE o fio TXD do sensor (GPIO%d do ESP) em até %d s <<<",
             num, CONFIG_D7_UART_RX, PM_D7_TEST_CABLE_WAIT_MS / 1000);
    vTaskDelay(pdMS_TO_TICKS(PM_D7_TEST_CABLE_WAIT_MS));

    esp_err_t ret_off = read_timed(&out, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);
    double off_ms = us_to_ms(elapsed_us);
    bool b_timing = off_ms >= PM_D7_TEST_TIMEOUT_MS - 100 && off_ms <= PM_D7_TEST_TIMEOUT_MS + 500;
    bool b_untouched = out.pm1_0_cf1 == 0xFFFF;

    ESP_LOGW(TAG, ">>> PM%d: RECONECTE o fio em até %d s <<<",
             num, PM_D7_TEST_CABLE_WAIT_MS / 1000);
    vTaskDelay(pdMS_TO_TICKS(PM_D7_TEST_CABLE_WAIT_MS));

    esp_err_t ret_on = read_timed(&out, PM_D7_TEST_TIMEOUT_MS, &elapsed_us);

    bool b_ok = ret_off == ESP_ERR_TIMEOUT && b_timing && b_untouched
             && ret_on == ESP_OK;
    report(name, b_ok,
           "desconectado: %s em %.0f ms (struct %s); reconectado: %s",
           esp_err_to_name(ret_off), off_ms,
           b_untouched ? "intacta" : "ALTERADA", esp_err_to_name(ret_on));
}
#endif

/***********************************************
* Execução
*/
void pm_d7_test_run(void)
{
    pass_count = 0;
    fail_count = 0;

    test_estado_e_argumentos(1);
    test_init_deinit(2);
    test_leitura_normal(3);
    test_buffer_descartado(4);
#if PM_D7_TEST_MANUAL
    test_resposta_estimulo(5);
    test_sensor_desconectado(6);
#endif

    ESP_LOGI(TAG, "PM_D7_TEST_RESULT: pass=%d fail=%d", pass_count, fail_count);
}