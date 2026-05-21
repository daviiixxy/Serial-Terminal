/*
 * simulator.c - Implementacao do Modulo de Simulacao de Telemetria
 *
 * Gera dados de sensores matematicamente para simular o comportamento
 * de um microcontrolador real transmitindo pela UART.
 *
 * Os valores simulados sao:
 *   - Temperatura: onda senoidal suave entre 20-35 C com ruido gaussiano
 *   - Umidade:     variacao lenta entre 40-80%
 *   - Potenciometro: leitura de ADC de 10 bits (0-1023)
 *
 * Isso e extremamente util para testar e demonstrar a aplicacao
 * sem precisar de hardware fisico conectado.
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#include "simulator.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

/* Constante matematica PI */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * simulator_init
 *
 * Inicializa o simulador com valores base e semeia o gerador de numeros
 * aleatorios para produzir ruido nos sinais simulados.
 * ============================================================================ */
void simulator_init(Simulator *sim)
{
    if (!sim) return;

    sim->isRunning   = 0;
    sim->sampleCount = 0;
    sim->temperature = 25.0f;
    sim->humidity    = 60.0f;
    sim->potValue    = 512;

    /* Semeia o gerador de numeros aleatorios */
    srand((unsigned int)time(NULL));
}

/* ============================================================================
 * Funcao auxiliar: gera um numero aleatorio float entre -1.0 e +1.0
 * Simula o ruido eletrico/termico presente em sensores reais.
 * ============================================================================ */
static float noise(void)
{
    return ((float)rand() / (float)RAND_MAX) * 2.0f - 1.0f;
}

/* ============================================================================
 * simulator_generate
 *
 * Calcula os proximos valores dos sensores usando funcoes matematicas
 * e formata a saida como uma string estilo serial de microcontrolador.
 *
 * O formato da saida simula mensagens tipicas de firmware embarcado:
 *   "[MCU] Temp: 24.5 C | Umid: 62.3% | ADC: 512 | Amostra: 42"
 *
 * A variacao senoidal da temperatura simula um ambiente com ciclos
 * termicos (aquecimento e resfriamento), enquanto o ruido simula
 * a imprecisao natural dos conversores ADC reais.
 * ============================================================================ */
void simulator_generate(Simulator *sim, char *msgOut, int maxLen)
{
    if (!sim || !msgOut || maxLen <= 0) return;

    sim->sampleCount++;

    /*
     * Temperatura: base de 27.5 C com oscilacao senoidal de +/- 7.5 C
     * e ruido aleatorio de +/- 0.3 C.
     * Periodo: ~100 amostras (se amostragem = 1 Hz, ~100 segundos por ciclo)
     */
    float t = (float)sim->sampleCount;
    sim->temperature = 27.5f + 7.5f * sinf(2.0f * (float)M_PI * t / 100.0f)
                       + noise() * 0.3f;

    /*
     * Umidade: variacao mais lenta (periodo de ~200 amostras)
     * com base em 60% e amplitude de +/- 15%
     */
    sim->humidity = 60.0f + 15.0f * sinf(2.0f * (float)M_PI * t / 200.0f)
                    + noise() * 0.5f;

    /*
     * Potenciometro (ADC): simula a rotacao de um potenciometro
     * conectado a um conversor analogico-digital de 10 bits (0-1023).
     * Usa uma onda triangular para simular giros lentos.
     */
    int triWave = (int)(512.0f + 400.0f * sinf(2.0f * (float)M_PI * t / 150.0f));
    sim->potValue = triWave + (rand() % 10 - 5);  /* ruido de +/- 5 */

    /* Garante que o valor do ADC fique dentro dos limites de 10 bits */
    if (sim->potValue < 0) sim->potValue = 0;
    if (sim->potValue > 1023) sim->potValue = 1023;

    /* Formata a mensagem no estilo tipico de firmware embarcado */
    snprintf(msgOut, maxLen,
             "[MCU] Temp: %.1f C | Umid: %.1f%% | ADC: %d | Amostra: %d",
             sim->temperature, sim->humidity,
             sim->potValue, sim->sampleCount);
}
