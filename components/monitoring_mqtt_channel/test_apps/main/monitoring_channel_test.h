#ifndef MONITORING_CHANNEL_TEST_H
#define MONITORING_CHANNEL_TEST_H

/* Executa os testes de monitoring_mqtt_channel_send.
 *
 * Pré-requisitos: Wi-Fi e mqtt_service_init() já chamados. A função espera
 * até 30 s pela conexão com o broker.
 *
 * Os testes M3, M4 e M5 pedem ação manual (assinante e parar o broker).
 * Para pular, compile com -DMON_TEST_MANUAL=0. */
void monitoring_channel_test_run(void);

#endif // MONITORING_CHANNEL_TEST_H
