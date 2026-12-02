#ifndef PM_D7_TEST_H
#define PM_D7_TEST_H

/* Executa os testes do d7_component (sensor de PM).
 *
 * Pré-requisitos: o sensor ligado nos pinos do Kconfig e o pm_d7_init() ainda
 * NÃO chamado (o PM1 confere o estado sem inicialização).
 *
 * O PM5 e o PM6 pedem ação manual (estímulo no sensor e desconectar um fio).
 * Para pulá-los, compile com -DPM_D7_TEST_MANUAL=0. */
void pm_d7_test_run(void);

#endif // PM_D7_TEST_H
