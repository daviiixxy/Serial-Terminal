/*
 * serial.c - Implementacao do Modulo de Comunicacao Serial (Win32 API)
 *
 * Utiliza as funcoes nativas do Windows para acessar portas COM:
 *   - CreateFile   : Abre a porta como um arquivo especial do sistema.
 *   - SetCommState : Configura os parametros da comunicacao (DCB).
 *   - SetCommTimeouts : Define timeouts para leitura nao-bloqueante.
 *   - ReadFile / WriteFile : Transferencia de dados.
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#include "serial.h"
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * serial_enumerate
 *
 * Percorre as chaves do registro do Windows em
 * HKEY_LOCAL_MACHINE\HARDWARE\DEVICEMAP\SERIALCOMM
 * para descobrir quais portas COM estao fisicamente presentes no sistema.
 * ============================================================================ */
int serial_enumerate(char portList[][COM_NAME_LEN], int maxPorts)
{
    HKEY hKey;
    int  count = 0;

    /* Tenta abrir a chave do registro que lista as portas seriais */
    LONG result = RegOpenKeyExA(
        HKEY_LOCAL_MACHINE,
        "HARDWARE\\DEVICEMAP\\SERIALCOMM",
        0,
        KEY_READ,
        &hKey
    );

    if (result != ERROR_SUCCESS) {
        /* Nenhuma porta serial encontrada ou acesso negado */
        return 0;
    }

    /* Itera sobre todos os valores dentro da chave */
    for (DWORD i = 0; i < 256 && count < maxPorts; i++) {
        char  valueName[256];
        DWORD valueNameLen = sizeof(valueName);
        char  portName[COM_NAME_LEN];
        DWORD portNameLen = sizeof(portName);
        DWORD type;

        result = RegEnumValueA(
            hKey,
            i,
            valueName,
            &valueNameLen,
            NULL,
            &type,
            (LPBYTE)portName,
            &portNameLen
        );

        if (result == ERROR_NO_MORE_ITEMS)
            break;

        if (result == ERROR_SUCCESS && type == REG_SZ) {
            /* Copia o nome da porta (ex: "COM3") para o array de saida */
            strncpy(portList[count], portName, COM_NAME_LEN - 1);
            portList[count][COM_NAME_LEN - 1] = '\0';
            count++;
        }
    }

    RegCloseKey(hKey);
    return count;
}

/* ============================================================================
 * serial_open
 *
 * Abre a porta COM especificada e configura a estrutura DCB
 * (Data Communication Block) com os parametros de comunicacao.
 * ============================================================================ */
int serial_open(SerialPort *sp, const char *portName, DWORD baudRate)
{
    if (!sp || !portName) return 0;

    /*
     * O Windows exige o prefixo "\\.\\" para portas COM com numero >= 10.
     * Ex: "\\\\.\\COM10". Usamos esse formato para todas as portas
     * por seguranca e compatibilidade.
     */
    char fullPath[64];
    snprintf(fullPath, sizeof(fullPath), "\\\\.\\%s", portName);

    /* Abre a porta serial como um arquivo do sistema */
    sp->hPort = CreateFileA(
        fullPath,
        GENERIC_READ | GENERIC_WRITE,  /* Leitura e escrita                */
        0,                              /* Sem compartilhamento             */
        NULL,                           /* Seguranca padrao                 */
        OPEN_EXISTING,                  /* A porta deve existir             */
        0,                              /* Atributos normais (sincrono)     */
        NULL                            /* Sem template                     */
    );

    if (sp->hPort == INVALID_HANDLE_VALUE) {
        sp->isOpen = 0;
        return 0;
    }

    /* -----------------------------------------------------------------------
     * Configura o DCB (Data Communication Block)
     *
     * O DCB e a estrutura central que define TODOS os parametros da
     * comunicacao serial: velocidade, bits de dados, paridade, stop bits.
     * Essa e a mesma estrutura que o microcontrolador configura no
     * seu periferico UART internamente.
     * ----------------------------------------------------------------------- */
    DCB dcb;
    memset(&dcb, 0, sizeof(DCB));
    dcb.DCBlength = sizeof(DCB);

    if (!GetCommState(sp->hPort, &dcb)) {
        CloseHandle(sp->hPort);
        sp->isOpen = 0;
        return 0;
    }

    dcb.BaudRate = baudRate;       /* Velocidade de transmissao (bps)       */
    dcb.ByteSize = 8;             /* 8 bits de dados por quadro            */
    dcb.Parity   = NOPARITY;      /* Sem bit de paridade                   */
    dcb.StopBits = ONESTOPBIT;    /* 1 bit de parada                       */

    /* Desativa controle de fluxo por hardware (RTS/CTS) e software (XON/XOFF) */
    dcb.fOutxCtsFlow  = FALSE;
    dcb.fRtsControl   = RTS_CONTROL_DISABLE;
    dcb.fOutX         = FALSE;
    dcb.fInX          = FALSE;
    dcb.fDtrControl   = DTR_CONTROL_ENABLE;

    if (!SetCommState(sp->hPort, &dcb)) {
        CloseHandle(sp->hPort);
        sp->isOpen = 0;
        return 0;
    }

    /* -----------------------------------------------------------------------
     * Configura Timeouts
     *
     * Define que a funcao ReadFile retorne imediatamente se nao houver
     * dados disponiveis, evitando que a thread de leitura trave a GUI.
     * Esse conceito e analogo a configuracao de "non-blocking I/O"
     * em sistemas embarcados com interrupcoes ou DMA.
     * ----------------------------------------------------------------------- */
    COMMTIMEOUTS timeouts;
    timeouts.ReadIntervalTimeout         = 50;   /* ms entre bytes         */
    timeouts.ReadTotalTimeoutMultiplier  = 0;
    timeouts.ReadTotalTimeoutConstant    = 100;  /* timeout total de read  */
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant   = 100;  /* timeout total de write */

    if (!SetCommTimeouts(sp->hPort, &timeouts)) {
        CloseHandle(sp->hPort);
        sp->isOpen = 0;
        return 0;
    }

    /* Limpa quaisquer dados residuais nos buffers internos da porta */
    PurgeComm(sp->hPort, PURGE_RXCLEAR | PURGE_TXCLEAR);

    /* Salva as configuracoes na estrutura */
    strncpy(sp->portName, portName, COM_NAME_LEN - 1);
    sp->portName[COM_NAME_LEN - 1] = '\0';
    sp->baudRate = baudRate;
    sp->isOpen   = 1;

    return 1;
}

/* ============================================================================
 * serial_close
 *
 * Fecha o handle da porta e reseta o estado da estrutura.
 * ============================================================================ */
void serial_close(SerialPort *sp)
{
    if (sp && sp->isOpen) {
        CloseHandle(sp->hPort);
        sp->hPort  = INVALID_HANDLE_VALUE;
        sp->isOpen = 0;
    }
}

/* ============================================================================
 * serial_read
 *
 * Realiza uma leitura nao-bloqueante na porta serial.
 * Retorna o numero de bytes lidos, ou 0 se nenhum byte estava disponivel.
 *
 * Internamente, a funcao ReadFile do Windows verifica o buffer de
 * recepcao do driver da UART. Se houver dados no FIFO, eles sao copiados
 * para o buffer do usuario. Caso contrario, a funcao retorna apos
 * o timeout configurado acima.
 * ============================================================================ */
int serial_read(SerialPort *sp, char *buffer, int maxLen)
{
    if (!sp || !sp->isOpen || !buffer || maxLen <= 0)
        return 0;

    DWORD bytesRead = 0;
    if (!ReadFile(sp->hPort, buffer, (DWORD)maxLen, &bytesRead, NULL))
        return 0;

    return (int)bytesRead;
}

/* ============================================================================
 * serial_write
 *
 * Transmite um bloco de bytes pela porta serial.
 * Envia os dados ao buffer de transmissao (TX FIFO) do driver UART
 * do Windows, que os transmite bit a bit na velocidade do Baud Rate.
 * ============================================================================ */
int serial_write(SerialPort *sp, const char *data, int len)
{
    if (!sp || !sp->isOpen || !data || len <= 0)
        return 0;

    DWORD bytesWritten = 0;
    if (!WriteFile(sp->hPort, data, (DWORD)len, &bytesWritten, NULL))
        return 0;

    return (int)bytesWritten;
}
