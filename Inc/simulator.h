/*
 * simulator.h - Modulo de Simulacao de Telemetria Serial
 *
 * Gera strings de texto periodicas simulando um microcontrolador
 * que envia dados de sensores pela porta serial (UART).
 * Permite demonstracoes completas da aplicacao sem hardware real.
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#ifndef SIMULATOR_H
#define SIMULATOR_H

/* Tamanho maximo da mensagem gerada pelo simulador */
#define SIM_MSG_LEN 256

/* Estrutura que controla o estado do simulador */
typedef struct {
    int   isRunning;       /* Flag: 1 = simulando, 0 = parado           */
    int   sampleCount;     /* Contador de amostras geradas               */
    float temperature;     /* Ultima temperatura simulada (Celsius)      */
    float humidity;        /* Ultima umidade simulada (%)                 */
    int   potValue;        /* Ultimo valor do potenciometro (0-1023 ADC) */
} Simulator;

/* ============================================================================
 * Funcoes Publicas
 * ============================================================================ */

/*
 * simulator_init - Inicializa a estrutura do simulador.
 *
 * Parametros:
 *   sim - Ponteiro para a estrutura Simulator.
 */
void simulator_init(Simulator *sim);

/*
 * simulator_generate - Gera a proxima mensagem simulada de telemetria.
 *
 * Simula dados de um microcontrolador com:
 *   - Sensor de temperatura (variacao senoidal + ruido)
 *   - Sensor de umidade
 *   - Leitura de potenciometro (ADC de 10 bits)
 *
 * Parametros:
 *   sim    - Ponteiro para a estrutura Simulator.
 *   msgOut - Buffer para receber a mensagem gerada.
 *   maxLen - Tamanho maximo do buffer.
 */
void simulator_generate(Simulator *sim, char *msgOut, int maxLen);

#endif /* SIMULATOR_H */
