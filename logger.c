/*
 * logger.c - Implementacao do Modulo de Data Logging
 *
 * Gerencia a criacao de arquivos de log em formato texto (.log),
 * incluindo timestamps de alta precisao (milissegundos) em cada
 * linha gravada. Os arquivos sao nomeados com a data e hora
 * da sessao para facilitar organizacao e analise posterior.
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#include "logger.h"
#include <windows.h>
#include <string.h>
#include <direct.h>   /* Para _mkdir no Windows */

/* Nome da subpasta onde os logs serao armazenados */
#define LOG_FOLDER "logs"

/* ============================================================================
 * logger_get_directory
 *
 * Retorna o caminho do diretorio de logs. Cria a pasta se nao existir.
 * Os logs sao armazenados em uma subpasta "logs" no mesmo diretorio
 * do executavel, mantendo tudo organizado.
 * ============================================================================ */
void logger_get_directory(char *dirOut, int maxLen)
{
    /* Obtem o diretorio do executavel em execucao */
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);

    /* Remove o nome do executavel, deixando apenas o diretorio */
    char *lastSlash = strrchr(exePath, '\\');
    if (lastSlash) *lastSlash = '\0';

    snprintf(dirOut, maxLen, "%s\\%s", exePath, LOG_FOLDER);

    /* Cria o diretorio de logs se ele nao existir */
    _mkdir(dirOut);
}

/* ============================================================================
 * logger_start
 *
 * Cria um novo arquivo de log com nome contendo a data e hora atuais.
 * Formato: log_serial_YYYYMMDD_HHMMSS.log
 *
 * Isso e analogo a funcao de "data logging" encontrada em sistemas
 * embarcados que gravam leituras de sensores em cartoes SD ou
 * memorias flash externas.
 * ============================================================================ */
int logger_start(DataLogger *dl)
{
    if (!dl) return 0;

    /* Obtem a data e hora local do sistema */
    SYSTEMTIME st;
    GetLocalTime(&st);

    /* Monta o caminho do diretorio de logs */
    char logDir[LOG_PATH_LEN];
    logger_get_directory(logDir, LOG_PATH_LEN);

    /* Gera o nome do arquivo com timestamp */
    snprintf(dl->filePath, LOG_PATH_LEN,
             "%s\\log_serial_%04d%02d%02d_%02d%02d%02d.log",
             logDir,
             st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, st.wSecond);

    /* Abre o arquivo para escrita (modo append para seguranca) */
    dl->file = fopen(dl->filePath, "a");
    if (!dl->file) {
        dl->isActive = 0;
        return 0;
    }

    dl->isActive  = 1;
    dl->lineCount = 0;

    /* Escreve o cabecalho do arquivo de log */
    fprintf(dl->file,
            "======================================================\n"
            " Terminal Serial - Log de Sessao\n"
            " Data: %02d/%02d/%04d  Hora: %02d:%02d:%02d\n"
            "======================================================\n\n",
            st.wDay, st.wMonth, st.wYear,
            st.wHour, st.wMinute, st.wSecond);
    fflush(dl->file);

    return 1;
}

/* ============================================================================
 * logger_write
 *
 * Grava uma linha no arquivo de log com timestamp preciso em milissegundos.
 *
 * O formato e:
 *   [HH:MM:SS.mmm] texto_recebido
 *
 * A funcao faz flush imediato para garantir que os dados nao se percam
 * em caso de queda de energia ou fechamento inesperado, exatamente como
 * um firmware de data logger embarcado deve operar.
 * ============================================================================ */
void logger_write(DataLogger *dl, const char *text)
{
    if (!dl || !dl->isActive || !dl->file || !text)
        return;

    /* Obtem o horario atual com precisao de milissegundos */
    SYSTEMTIME st;
    GetLocalTime(&st);

    /* Escreve a linha formatada com timestamp */
    fprintf(dl->file, "[%02d:%02d:%02d.%03d] %s\n",
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
            text);

    /* Flush imediato para seguranca dos dados */
    fflush(dl->file);
    dl->lineCount++;
}

/* ============================================================================
 * logger_stop
 *
 * Finaliza a sessao de logging e fecha o arquivo de forma segura.
 * ============================================================================ */
void logger_stop(DataLogger *dl)
{
    if (dl && dl->isActive && dl->file) {
        SYSTEMTIME st;
        GetLocalTime(&st);

        fprintf(dl->file,
                "\n======================================================\n"
                " Sessao encerrada em %02d:%02d:%02d - %d linhas gravadas\n"
                "======================================================\n",
                st.wHour, st.wMinute, st.wSecond, dl->lineCount);
        fflush(dl->file);
        fclose(dl->file);

        dl->file     = NULL;
        dl->isActive = 0;
    }
}
