#ifndef MQTT_SERVICE_ACK_TEST_H
#define MQTT_SERVICE_ACK_TEST_H

/* Executa os testes de mqtt_service_publish_tracked e mqtt_service_wait_ack.
 *
 * Pré-requisitos: Wi-Fi e mqtt_service_init() já chamados. A função espera
 * até 30 s pela conexão com o broker.
 *
 * Os testes 6 e 7 pedem ação manual (parar o broker ou derrubar a rede).
 * Para pular, compile com -DACK_TEST_MANUAL=0. */
void mqtt_service_ack_test_run(void);

#endif // MQTT_SERVICE_ACK_TEST_H
