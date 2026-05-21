/*
 * serial.h - Modulo de Comunicacao Serial (Win32 API)
 * 
 * Fornece funcoes para enumerar portas COM, abrir/fechar conexoes
 * e realizar leitura/escrita de dados pela porta serial no Windows.
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#ifndef SERIAL_H
#define SERIAL_H

#include <windows.h>

/* Numero maximo de portas COM que podem ser detectadas */
#define MAX_COM_PORTS 32

/* Tamanho maximo do nome de uma porta COM (ex: "COM10") */
#define COM_NAME_LEN  16

/* Tamanho do buffer interno de leitura serial */
#define SERIAL_RX_BUF 4096

/* Estrutura que representa uma conexao serial aberta */
typedef struct {
    HANDLE  hPort;                      /* Handle do Windows para a porta COM     */
    char    portName[COM_NAME_LEN];     /* Nome da porta (ex: "COM3")             */
    DWORD   baudRate;                   /* Velocidade configurada (ex: 115200)    */
    int     isOpen;                     /* Flag: 1 = conectado, 0 = desconectado  */
} SerialPort;

/* ============================================================================
 * Funcoes Publicas
 * ============================================================================ */

/*
 * serial_enumerate - Busca portas COM ativas no registro do Windows.
 *
 * Parametros:
 *   portList  - Array de strings para receber os nomes das portas encontradas.
 *   maxPorts  - Tamanho maximo do array portList.
 *
 * Retorno: Numero de portas encontradas (0 se nenhuma).
 */
int serial_enumerate(char portList[][COM_NAME_LEN], int maxPorts);

/*
 * serial_open - Abre e configura uma porta COM.
 *
 * Parametros:
 *   sp       - Ponteiro para a estrutura SerialPort a ser inicializada.
 *   portName - Nome da porta (ex: "COM3").
 *   baudRate - Velocidade de comunicacao (ex: 9600, 115200).
 *
 * Retorno: 1 em sucesso, 0 em falha.
 */
int serial_open(SerialPort *sp, const char *portName, DWORD baudRate);

/*
 * serial_close - Fecha a conexao serial de forma segura.
 *
 * Parametros:
 *   sp - Ponteiro para a estrutura SerialPort aberta.
 */
void serial_close(SerialPort *sp);

/*
 * serial_read - Le bytes disponiveis na porta serial (nao-bloqueante).
 *
 * Parametros:
 *   sp     - Ponteiro para a estrutura SerialPort aberta.
 *   buffer - Buffer para armazenar os bytes lidos.
 *   maxLen - Tamanho maximo do buffer.
 *
 * Retorno: Numero de bytes efetivamente lidos (0 se nenhum disponivel).
 */
int serial_read(SerialPort *sp, char *buffer, int maxLen);

/*
 * serial_write - Envia uma string pela porta serial.
 *
 * Parametros:
 *   sp   - Ponteiro para a estrutura SerialPort aberta.
 *   data - String a ser transmitida.
 *   len  - Numero de bytes a enviar.
 *
 * Retorno: Numero de bytes efetivamente escritos.
 */
int serial_write(SerialPort *sp, const char *data, int len);

#endif /* SERIAL_H */
