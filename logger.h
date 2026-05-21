/*
 * logger.h - Modulo de Data Logging (Gravacao de Dados em Arquivo)
 *
 * Permite a gravacao automatica de todos os dados recebidos pela
 * porta serial em um arquivo de log com carimbo de data/hora,
 * facilitando a analise posterior dos dados.
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>

/* Tamanho maximo do caminho do arquivo de log */
#define LOG_PATH_LEN 260

/* Estrutura que gerencia o estado do logger */
typedef struct {
    FILE *file;                  /* Ponteiro para o arquivo aberto  */
    char  filePath[LOG_PATH_LEN]; /* Caminho completo do arquivo    */
    int   isActive;              /* Flag: 1 = gravando, 0 = parado */
    int   lineCount;             /* Contador de linhas gravadas     */
} DataLogger;

/* ============================================================================
 * Funcoes Publicas
 * ============================================================================ */

/*
 * logger_start - Inicia o logger, criando um arquivo com nome baseado
 *                na data e hora atuais.
 *
 * Parametros:
 *   dl - Ponteiro para a estrutura DataLogger.
 *
 * Retorno: 1 em sucesso, 0 em falha.
 */
int logger_start(DataLogger *dl);

/*
 * logger_write - Grava uma linha de texto no arquivo de log com timestamp.
 *
 * Parametros:
 *   dl   - Ponteiro para o DataLogger ativo.
 *   text - Texto a ser gravado.
 */
void logger_write(DataLogger *dl, const char *text);

/*
 * logger_stop - Fecha o arquivo de log de forma segura.
 *
 * Parametros:
 *   dl - Ponteiro para o DataLogger.
 */
void logger_stop(DataLogger *dl);

/*
 * logger_get_directory - Retorna o diretorio onde os logs sao armazenados.
 *
 * Parametros:
 *   dirOut  - Buffer para receber o caminho do diretorio.
 *   maxLen  - Tamanho maximo do buffer.
 */
void logger_get_directory(char *dirOut, int maxLen);

#endif /* LOGGER_H */
