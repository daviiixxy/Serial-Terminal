/*
 * main.c - Terminal Serial GUI Nativo (Win32 API)
 *
 * Ponto de entrada da aplicacao. Cria uma janela nativa do Windows
 * com interface grafica completa para comunicacao serial, incluindo:
 *   - Selecao de porta COM e Baud Rate via Combobox
 *   - Area de terminal com auto-scroll para exibicao de dados (Rx)
 *   - Campo de envio de comandos ao microcontrolador (Tx)
 *   - Modo de simulacao integrado para demonstracoes sem hardware
 *   - Data logging automatico em arquivo
 *
 * A arquitetura utiliza uma thread em segundo plano para leitura
 * da porta serial, garantindo que a interface permaneca 100%
 * responsiva em todos os momentos — conceito analogo ao uso de
 * interrupcoes em firmware embarcado para tratamento de UART.
 *
 * Compilacao (GCC/MinGW):
 *   gcc -O2 main.c serial.c logger.c simulator.c -o terminal_serial.exe -mwindows -lm
 *
 * Autor: Davi
 * Disciplina: Microcontroladores e Processadores - UEA
 */

#define _WIN32_WINNT 0x0601  /* Windows 7+ */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include <process.h>   /* Para _beginthreadex */

#include "serial.h"
#include "logger.h"
#include "simulator.h"

/* ============================================================================
 * Constantes e Identificadores dos Controles da GUI
 *
 * Cada botao, combobox e caixa de texto recebe um ID unico para que
 * o Windows possa notificar a WindowProc sobre qual controle foi
 * acionado pelo usuario (similar ao tratamento de interrupcoes
 * em um microcontrolador, onde cada periferico tem seu vetor).
 * ============================================================================ */

/* IDs dos controles */
#define ID_COMBO_PORT       101
#define ID_COMBO_BAUD       102
#define ID_BTN_CONNECT      103
#define ID_BTN_DISCONNECT   104
#define ID_BTN_REFRESH      105
#define ID_BTN_SIMULATE     106
#define ID_EDIT_TERMINAL    107
#define ID_EDIT_SEND        108
#define ID_BTN_SEND         109
#define ID_BTN_CLEAR        110
#define ID_BTN_LOGS         111
#define ID_LABEL_STATUS     112
#define ID_TIMER_SIM        201

/* Dimensoes da janela */
#define WINDOW_W  780
#define WINDOW_H  620

/* Cores do tema escuro */
#define CLR_BG_DARK       RGB(30, 30, 36)
#define CLR_BG_PANEL      RGB(40, 42, 54)
#define CLR_BG_TERMINAL   RGB(24, 24, 32)
#define CLR_TEXT_PRIMARY   RGB(230, 230, 240)
#define CLR_TEXT_DIM       RGB(140, 145, 160)
#define CLR_ACCENT_CYAN    RGB(80, 200, 220)
#define CLR_ACCENT_GREEN   RGB(80, 220, 120)
#define CLR_ACCENT_RED     RGB(220, 80, 80)
#define CLR_ACCENT_YELLOW  RGB(240, 200, 80)
#define CLR_BORDER         RGB(60, 64, 80)

/* Mensagem customizada para adicionar texto ao terminal a partir da thread */
#define WM_APPEND_TEXT  (WM_USER + 1)

/* ============================================================================
 * Variaveis Globais da Aplicacao
 *
 * Em uma aplicacao Win32 classica, o estado global e mantido em
 * variaveis de modulo. Em sistemas embarcados, isso e analogo
 * aos registradores globais de estado e flags de interrupcao.
 * ============================================================================ */

/* Handles dos controles da GUI */
static HWND hWndMain       = NULL;  /* Janela principal                     */
static HWND hComboPort     = NULL;  /* Dropdown de portas COM               */
static HWND hComboBaud     = NULL;  /* Dropdown de velocidades              */
static HWND hBtnConnect    = NULL;  /* Botao Conectar                       */
static HWND hBtnDisconnect = NULL;  /* Botao Desconectar                    */
static HWND hBtnRefresh    = NULL;  /* Botao Atualizar Portas               */
static HWND hBtnSimulate   = NULL;  /* Botao Modo Simulacao                 */
static HWND hEditTerminal  = NULL;  /* Area de texto do terminal (Rx)       */
static HWND hEditSend      = NULL;  /* Campo de texto para envio (Tx)       */
static HWND hBtnSend       = NULL;  /* Botao Enviar                         */
static HWND hBtnClear      = NULL;  /* Botao Limpar Terminal                */
static HWND hBtnLogs       = NULL;  /* Botao Abrir Pasta de Logs            */
static HWND hLabelStatus   = NULL;  /* Label de status na barra inferior    */

/* Estado da aplicacao */
static SerialPort  g_serial;        /* Instancia da conexao serial          */
static DataLogger  g_logger;        /* Instancia do logger                  */
static Simulator   g_simulator;     /* Instancia do simulador               */
static HANDLE      g_rxThread = NULL; /* Handle da thread de recepcao       */
static volatile int g_threadRun = 0;  /* Flag para controle da thread       */
static volatile int g_simMode   = 0;  /* Flag do modo simulacao             */

/* Brushes para pintura dos paineis */
static HBRUSH hBrushBg      = NULL;
static HBRUSH hBrushPanel   = NULL;
static HBRUSH hBrushTerminal= NULL;

/* Fonte monospacada para o terminal */
static HFONT hFontTerminal  = NULL;
static HFONT hFontUI        = NULL;
static HFONT hFontTitle     = NULL;

/* Baud rates disponiveis */
static const DWORD baudRates[] = {
    4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600
};
static const int numBaudRates = sizeof(baudRates) / sizeof(baudRates[0]);

/* ============================================================================
 * Prototipos de Funcoes
 * ============================================================================ */

static LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);
static void    CreateGUIControls(HWND hwnd);
static void    RefreshPortList(void);
static void    DoConnect(void);
static void    DoDisconnect(void);
static void    DoSend(void);
static void    ToggleSimulation(void);
static void    AppendToTerminal(const char *text);
static void    UpdateStatusBar(const char *text, COLORREF color);
static unsigned __stdcall RxThreadFunc(void *param);
static LRESULT CALLBACK EditSubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

/* ============================================================================
 * WinMain - Ponto de Entrada da Aplicacao GUI
 *
 * No Windows, aplicacoes graficas usam WinMain ao inves de main().
 * Aqui criamos a janela principal e entramos no laco de mensagens.
 *
 * O "laco de mensagens" (Message Loop) e o equivalente ao "super loop"
 * (while(1)) de um firmware embarcado — ele fica rodando continuamente,
 * processando eventos (cliques, teclas, timers) assim como o firmware
 * processa interrupcoes e flags de periferico.
 * ============================================================================ */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow)
{
    (void)hPrevInstance;
    (void)lpCmdLine;

    /* Inicializa os controles comuns do Windows (para visual moderno) */
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    /* Cria os brushes de cor para os paineis */
    hBrushBg       = CreateSolidBrush(CLR_BG_DARK);
    hBrushPanel    = CreateSolidBrush(CLR_BG_PANEL);
    hBrushTerminal = CreateSolidBrush(CLR_BG_TERMINAL);

    /* Cria as fontes tipograficas */
    hFontTerminal = CreateFontA(
        15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas"
    );
    hFontUI = CreateFontA(
        14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );
    hFontTitle = CreateFontA(
        20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );

    /* -----------------------------------------------------------------------
     * Registra a classe da janela
     *
     * Toda janela no Windows precisa de uma "classe" registrada que define
     * seu comportamento (funcao de callback), icone e cursor. E analogo
     * a registrar um handler de interrupcao em um microcontrolador.
     * ----------------------------------------------------------------------- */
    WNDCLASSEXA wc = {0};
    wc.cbSize        = sizeof(WNDCLASSEXA);
    wc.lpfnWndProc   = WindowProc;
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = hBrushBg;
    wc.lpszClassName = "SerialTerminalClass";
    wc.hIcon         = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm       = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassExA(&wc)) {
        MessageBoxA(NULL, "Erro ao registrar classe da janela!",
                    "Erro Fatal", MB_ICONERROR);
        return 1;
    }

    /* Calcula o tamanho da janela incluindo bordas e barra de titulo */
    RECT rc = {0, 0, WINDOW_W, WINDOW_H};
    AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME, FALSE, 0);

    /* Cria a janela principal centralizada na tela */
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int winW = rc.right - rc.left;
    int winH = rc.bottom - rc.top;

    hWndMain = CreateWindowExA(
        0,
        "SerialTerminalClass",
        "Terminal Serial - Microcontroladores e Processadores (UEA)",
        (WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX) | WS_VISIBLE,
        (screenW - winW) / 2,     /* Posicao X centralizada       */
        (screenH - winH) / 2,     /* Posicao Y centralizada       */
        winW, winH,
        NULL, NULL, hInstance, NULL
    );

    if (!hWndMain) {
        MessageBoxA(NULL, "Erro ao criar janela principal!",
                    "Erro Fatal", MB_ICONERROR);
        return 1;
    }

    /* Inicializa os modulos */
    memset(&g_serial, 0, sizeof(g_serial));
    g_serial.hPort = INVALID_HANDLE_VALUE;
    memset(&g_logger, 0, sizeof(g_logger));
    simulator_init(&g_simulator);

    /* Exibe a janela */
    ShowWindow(hWndMain, nCmdShow);
    UpdateWindow(hWndMain);

    /* -----------------------------------------------------------------------
     * Laco de Mensagens (Message Loop)
     *
     * Equivalente ao "super loop" de um firmware:
     *   while(1) {
     *       processar_interrupcoes();
     *       executar_tarefa_principal();
     *   }
     *
     * O Windows envia mensagens (WM_PAINT, WM_COMMAND, WM_TIMER, etc.)
     * para a WindowProc, que as processa uma a uma.
     * ----------------------------------------------------------------------- */
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        /* Permite que Tab/Enter funcionem nos controles filhos */
        if (!IsDialogMessage(hWndMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    /* Limpeza de recursos ao fechar */
    DoDisconnect();
    logger_stop(&g_logger);
    DeleteObject(hBrushBg);
    DeleteObject(hBrushPanel);
    DeleteObject(hBrushTerminal);
    DeleteObject(hFontTerminal);
    DeleteObject(hFontUI);
    DeleteObject(hFontTitle);

    return (int)msg.wParam;
}

/* ============================================================================
 * WindowProc - Funcao de Callback de Mensagens
 *
 * Toda mensagem do sistema operacional (cliques, redesenho, timer,
 * fechamento) e roteada para esta funcao. E o equivalente ao vetor
 * de interrupcao de um microcontrolador — cada mensagem e um "evento"
 * que precisa ser tratado.
 *
 * WM_CREATE   -> Inicializacao (equivalente a setup() do Arduino)
 * WM_COMMAND  -> Botoes pressionados (equivalente a leitura de GPIO)
 * WM_TIMER    -> Timer periodico (equivalente a Timer ISR)
 * WM_CTLCOLOR -> Pintura customizada dos controles
 * WM_DESTROY  -> Finalizacao
 * ============================================================================ */
static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {

    /* ---- Criacao da janela (inicializacao) ---- */
    case WM_CREATE:
        CreateGUIControls(hwnd);
        RefreshPortList();
        UpdateStatusBar("Desconectado. Selecione uma porta COM ou ative o Simulador.", 0);
        return 0;

    /* ---- Mensagem customizada: Adicionar texto ao terminal ---- */
    case WM_APPEND_TEXT: {
        char *text = (char *)lParam;
        if (text) {
            AppendToTerminal(text);
            free(text);
        }
        return 0;
    }

    /* ---- Comando de controle (botoes, combobox) ---- */
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_BTN_CONNECT:
            DoConnect();
            break;
        case ID_BTN_DISCONNECT:
            DoDisconnect();
            break;
        case ID_BTN_REFRESH:
            RefreshPortList();
            break;
        case ID_BTN_SIMULATE:
            ToggleSimulation();
            break;
        case ID_BTN_SEND:
            DoSend();
            break;
        case ID_BTN_CLEAR:
            SetWindowTextA(hEditTerminal, "");
            break;
        case ID_BTN_LOGS: {
            char logDir[LOG_PATH_LEN];
            logger_get_directory(logDir, LOG_PATH_LEN);
            ShellExecuteA(NULL, "explore", logDir, NULL, NULL, SW_SHOWNORMAL);
            break;
        }
        /* Detectar Enter no campo de envio */
        case ID_EDIT_SEND:
            if (HIWORD(wParam) == EN_UPDATE) {
                /* Nao faz nada especial aqui, o Enter e tratado abaixo */
            }
            break;
        }
        return 0;

    /* ---- Timer do simulador ---- */
    case WM_TIMER:
        if (wParam == ID_TIMER_SIM && g_simMode) {
            char simMsg[SIM_MSG_LEN];
            simulator_generate(&g_simulator, simMsg, SIM_MSG_LEN - 3);
            strcat(simMsg, "\r\n");
            AppendToTerminal(simMsg);
            logger_write(&g_logger, simMsg);

            /* Atualiza a barra de status com contagem */
            char statusBuf[128];
            snprintf(statusBuf, sizeof(statusBuf),
                     "Simulacao ativa  |  Amostras: %d  |  Log: %s",
                     g_simulator.sampleCount,
                     g_logger.isActive ? "Gravando" : "Inativo");
            UpdateStatusBar(statusBuf, 0);
        }
        return 0;

    /* ---- Pintura de fundo dos controles (tema escuro) ---- */
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        HWND hCtl = (HWND)lParam;
        if (hCtl == hLabelStatus) {
            SetTextColor(hdc, CLR_ACCENT_CYAN);
            SetBkColor(hdc, CLR_BG_DARK);
            return (LRESULT)hBrushBg;
        }
        SetTextColor(hdc, CLR_TEXT_PRIMARY);
        SetBkColor(hdc, CLR_BG_DARK);
        return (LRESULT)hBrushBg;
    }

    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        HWND hCtl = (HWND)lParam;
        if (hCtl == hEditTerminal) {
            SetTextColor(hdc, CLR_ACCENT_GREEN);
            SetBkColor(hdc, CLR_BG_TERMINAL);
            return (LRESULT)hBrushTerminal;
        }
        /* Campo de envio */
        SetTextColor(hdc, CLR_TEXT_PRIMARY);
        SetBkColor(hdc, CLR_BG_PANEL);
        return (LRESULT)hBrushPanel;
    }

    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, CLR_TEXT_PRIMARY);
        SetBkColor(hdc, CLR_BG_PANEL);
        return (LRESULT)hBrushPanel;
    }

    /* ---- Pintura customizada da janela (paineis e bordas) ---- */
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        /* Fundo geral escuro */
        RECT rcClient;
        GetClientRect(hwnd, &rcClient);
        FillRect(hdc, &rcClient, hBrushBg);

        /* Titulo da aplicacao */
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, hFontTitle);
        SetTextColor(hdc, CLR_ACCENT_CYAN);
        RECT rcTitle = {20, 8, WINDOW_W - 20, 35};
        DrawTextA(hdc, "Terminal Serial", -1, &rcTitle, DT_LEFT | DT_SINGLELINE);

        /* Subtitulo */
        SelectObject(hdc, hFontUI);
        SetTextColor(hdc, CLR_TEXT_DIM);
        RECT rcSub = {20, 32, WINDOW_W - 20, 50};
        DrawTextA(hdc, "Microcontroladores e Processadores - UEA", -1, &rcSub, DT_LEFT | DT_SINGLELINE);

        /* Painel de Conexao - borda arredondada */
        HPEN hPen = CreatePen(PS_SOLID, 1, CLR_BORDER);
        SelectObject(hdc, hPen);
        SelectObject(hdc, hBrushPanel);
        RoundRect(hdc, 10, 52, WINDOW_W - 10, 120, 8, 8);

        /* Label "Porta:" */
        SetTextColor(hdc, CLR_TEXT_DIM);
        RECT rcLbl1 = {22, 63, 62, 80};
        DrawTextA(hdc, "Porta:", -1, &rcLbl1, DT_LEFT | DT_SINGLELINE);

        /* Label "Baud:" */
        RECT rcLbl2 = {195, 63, 232, 80};
        DrawTextA(hdc, "Baud:", -1, &rcLbl2, DT_LEFT | DT_SINGLELINE);

        /* Painel do Terminal - borda */
        SelectObject(hdc, hBrushPanel);
        RoundRect(hdc, 10, 125, WINDOW_W - 10, WINDOW_H - 100, 8, 8);

        /* Label "Recebido (Rx):" */
        SetTextColor(hdc, CLR_ACCENT_GREEN);
        SelectObject(hdc, hFontUI);
        RECT rcLblTerm = {22, 130, 200, 148};
        DrawTextA(hdc, "Recebido (Rx):", -1, &rcLblTerm, DT_LEFT | DT_SINGLELINE);

        /* Label "Enviar (Tx):" */
        SetTextColor(hdc, CLR_ACCENT_YELLOW);
        RECT rcLblSend = {22, WINDOW_H - 93, 200, WINDOW_H - 76};
        DrawTextA(hdc, "Enviar (Tx):", -1, &rcLblSend, DT_LEFT | DT_SINGLELINE);

        DeleteObject(hPen);
        EndPaint(hwnd, &ps);
        return 0;
    }

    /* ---- Intercepta tecla Enter no campo de envio ---- */
    case WM_KEYDOWN:
        if (wParam == VK_RETURN) {
            HWND hFocus = GetFocus();
            if (hFocus == hEditSend) {
                DoSend();
                return 0;
            }
        }
        break;

    /* ---- Fechamento da janela ---- */
    case WM_CLOSE:
        DoDisconnect();
        logger_stop(&g_logger);
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

/* ============================================================================
 * CreateGUIControls - Cria todos os elementos visuais da interface
 *
 * Instancia cada controle nativo do Windows (botoes, comboboxes, edits)
 * e os posiciona dentro da janela principal. Cada CreateWindowExA
 * corresponde a um elemento visivel que o usuario pode interagir.
 *
 * A organizacao visual e feita em 3 zonas:
 *   1. Barra de conexao (topo)
 *   2. Area do terminal (centro)
 *   3. Barra de envio + status (inferior)
 * ============================================================================ */
static void CreateGUIControls(HWND hwnd)
{
    HINSTANCE hInst = (HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE);

    /* ---- Barra de Conexao ---- */

    /* Combobox de Portas COM */
    hComboPort = CreateWindowExA(
        0, "COMBOBOX", "",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        22, 80, 160, 200,
        hwnd, (HMENU)ID_COMBO_PORT, hInst, NULL
    );
    SendMessage(hComboPort, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Combobox de Baud Rate */
    hComboBaud = CreateWindowExA(
        0, "COMBOBOX", "",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        195, 80, 110, 200,
        hwnd, (HMENU)ID_COMBO_BAUD, hInst, NULL
    );
    SendMessage(hComboBaud, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Popula o combobox de baud rates */
    for (int i = 0; i < numBaudRates; i++) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%lu", baudRates[i]);
        SendMessageA(hComboBaud, CB_ADDSTRING, 0, (LPARAM)buf);
    }
    /* Seleciona 115200 como padrao (indice 5) */
    SendMessage(hComboBaud, CB_SETCURSEL, 5, 0);

    /* Botao Atualizar Portas */
    hBtnRefresh = CreateWindowExA(
        0, "BUTTON", "Atualizar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        315, 78, 80, 28,
        hwnd, (HMENU)ID_BTN_REFRESH, hInst, NULL
    );
    SendMessage(hBtnRefresh, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Botao Conectar */
    hBtnConnect = CreateWindowExA(
        0, "BUTTON", "Conectar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        405, 78, 90, 28,
        hwnd, (HMENU)ID_BTN_CONNECT, hInst, NULL
    );
    SendMessage(hBtnConnect, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Botao Desconectar */
    hBtnDisconnect = CreateWindowExA(
        0, "BUTTON", "Desconectar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED,
        500, 78, 100, 28,
        hwnd, (HMENU)ID_BTN_DISCONNECT, hInst, NULL
    );
    SendMessage(hBtnDisconnect, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Botao Modo Simulacao */
    hBtnSimulate = CreateWindowExA(
        0, "BUTTON", "Simulador",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        612, 78, 148, 28,
        hwnd, (HMENU)ID_BTN_SIMULATE, hInst, NULL
    );
    SendMessage(hBtnSimulate, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* ---- Area do Terminal (Rx) ---- */
    hEditTerminal = CreateWindowExA(
        WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        20, 148, WINDOW_W - 40, WINDOW_H - 258,
        hwnd, (HMENU)ID_EDIT_TERMINAL, hInst, NULL
    );
    SendMessage(hEditTerminal, WM_SETFONT, (WPARAM)hFontTerminal, TRUE);
    /* Define o limite de texto do terminal (1 MB) */
    SendMessage(hEditTerminal, EM_SETLIMITTEXT, (WPARAM)(1024 * 1024), 0);

    /* ---- Barra de Envio (Tx) ---- */
    hEditSend = CreateWindowExA(
        WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
        22, WINDOW_H - 75, WINDOW_W - 310, 26,
        hwnd, (HMENU)ID_EDIT_SEND, hInst, NULL
    );
    SendMessage(hEditSend, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Botao Enviar */
    hBtnSend = CreateWindowExA(
        0, "BUTTON", "Enviar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        WINDOW_W - 280, WINDOW_H - 77, 80, 28,
        hwnd, (HMENU)ID_BTN_SEND, hInst, NULL
    );
    SendMessage(hBtnSend, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Botao Limpar Terminal */
    hBtnClear = CreateWindowExA(
        0, "BUTTON", "Limpar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        WINDOW_W - 192, WINDOW_H - 77, 80, 28,
        hwnd, (HMENU)ID_BTN_CLEAR, hInst, NULL
    );
    SendMessage(hBtnClear, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Botao Abrir Pasta de Logs */
    hBtnLogs = CreateWindowExA(
        0, "BUTTON", "Abrir Logs",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        WINDOW_W - 105, WINDOW_H - 77, 85, 28,
        hwnd, (HMENU)ID_BTN_LOGS, hInst, NULL
    );
    SendMessage(hBtnLogs, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* ---- Barra de Status (Inferior) ---- */
    hLabelStatus = CreateWindowExA(
        0, "STATIC", "",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        20, WINDOW_H - 40, WINDOW_W - 40, 20,
        hwnd, (HMENU)ID_LABEL_STATUS, hInst, NULL
    );
    SendMessage(hLabelStatus, WM_SETFONT, (WPARAM)hFontUI, TRUE);

    /* Subclassing do campo de envio para capturar Enter */
    SetWindowSubclass(hEditSend, (SUBCLASSPROC)EditSubclassProc, 0, 0);
}

/* ============================================================================
 * EditSubclassProc - Subclasse para capturar Enter no campo de envio
 *
 * Intercepta a tecla Enter no campo de texto de envio para que o
 * usuario possa enviar comandos pressionando Enter diretamente.
 * ============================================================================ */
static LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg,
                                          WPARAM wParam, LPARAM lParam,
                                          UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    (void)uIdSubclass;
    (void)dwRefData;

    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        DoSend();
        return 0;
    }
    if (msg == WM_CHAR && wParam == '\r') {
        /* Suprime o "beep" padrao do Edit ao pressionar Enter */
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

/* ============================================================================
 * RefreshPortList - Atualiza a lista de portas COM no dropdown
 *
 * Chama serial_enumerate() para buscar as portas ativas no registro
 * do Windows e popula o combobox para selecao do usuario.
 * ============================================================================ */
static void RefreshPortList(void)
{
    /* Limpa a lista atual */
    SendMessage(hComboPort, CB_RESETCONTENT, 0, 0);

    /* Busca portas disponiveis */
    char ports[MAX_COM_PORTS][COM_NAME_LEN];
    int count = serial_enumerate(ports, MAX_COM_PORTS);

    if (count == 0) {
        SendMessageA(hComboPort, CB_ADDSTRING, 0, (LPARAM)"(Nenhuma porta)");
    } else {
        for (int i = 0; i < count; i++) {
            SendMessageA(hComboPort, CB_ADDSTRING, 0, (LPARAM)ports[i]);
        }
    }

    /* Seleciona o primeiro item */
    SendMessage(hComboPort, CB_SETCURSEL, 0, 0);
}

/* ============================================================================
 * DoConnect - Abre a conexao serial com a porta e baud rate selecionados
 *
 * Le as selecoes dos comboboxes, abre a porta COM via serial_open(),
 * inicia o logger e cria a thread de recepcao em segundo plano.
 * ============================================================================ */
static void DoConnect(void)
{
    if (g_serial.isOpen || g_simMode) return;

    /* Obtem a porta selecionada */
    char portName[COM_NAME_LEN] = {0};
    int idx = (int)SendMessage(hComboPort, CB_GETCURSEL, 0, 0);
    if (idx == CB_ERR) {
        MessageBoxA(hWndMain, "Selecione uma porta COM!", "Aviso", MB_ICONWARNING);
        return;
    }
    SendMessageA(hComboPort, CB_GETLBTEXT, idx, (LPARAM)portName);

    if (strcmp(portName, "(Nenhuma porta)") == 0) {
        MessageBoxA(hWndMain,
                    "Nenhuma porta COM detectada.\n"
                    "Conecte um dispositivo ou use o Modo Simulador.",
                    "Aviso", MB_ICONWARNING);
        return;
    }

    /* Obtem o baud rate selecionado */
    int baudIdx = (int)SendMessage(hComboBaud, CB_GETCURSEL, 0, 0);
    if (baudIdx == CB_ERR) baudIdx = 5; /* 115200 padrao */
    DWORD baud = baudRates[baudIdx];

    /* Tenta abrir a porta */
    if (!serial_open(&g_serial, portName, baud)) {
        char errMsg[128];
        snprintf(errMsg, sizeof(errMsg),
                 "Falha ao abrir %s.\nVerifique se a porta nao esta em uso.",
                 portName);
        MessageBoxA(hWndMain, errMsg, "Erro de Conexao", MB_ICONERROR);
        return;
    }

    /* Inicia o data logger */
    logger_start(&g_logger);

    /* Inicia a thread de recepcao em segundo plano */
    g_threadRun = 1;
    g_rxThread = (HANDLE)_beginthreadex(NULL, 0, RxThreadFunc, NULL, 0, NULL);

    /* Atualiza a interface */
    EnableWindow(hBtnConnect, FALSE);
    EnableWindow(hBtnDisconnect, TRUE);
    EnableWindow(hComboPort, FALSE);
    EnableWindow(hComboBaud, FALSE);
    EnableWindow(hBtnSimulate, FALSE);

    char status[128];
    snprintf(status, sizeof(status),
             "Conectado: %s @ %lu bps  |  Log: Gravando",
             portName, baud);
    UpdateStatusBar(status, 0);

    char welcomeMsg[128];
    snprintf(welcomeMsg, sizeof(welcomeMsg),
             "--- Conectado a %s @ %lu bps ---\r\n", portName, baud);
    AppendToTerminal(welcomeMsg);
}

/* ============================================================================
 * DoDisconnect - Fecha a conexao serial e para a thread de recepcao
 * ============================================================================ */
static void DoDisconnect(void)
{
    /* Para o simulador se estiver ativo */
    if (g_simMode) {
        g_simMode = 0;
        KillTimer(hWndMain, ID_TIMER_SIM);
        SetWindowTextA(hBtnSimulate, "Simulador");
    }

    /* Para a thread de recepcao */
    if (g_rxThread) {
        g_threadRun = 0;
        WaitForSingleObject(g_rxThread, 2000);
        CloseHandle(g_rxThread);
        g_rxThread = NULL;
    }

    /* Fecha a porta serial */
    if (g_serial.isOpen) {
        serial_close(&g_serial);
        AppendToTerminal("--- Desconectado ---\r\n");
    }

    /* Para o logger */
    logger_stop(&g_logger);

    /* Restaura os controles */
    EnableWindow(hBtnConnect, TRUE);
    EnableWindow(hBtnDisconnect, FALSE);
    EnableWindow(hComboPort, TRUE);
    EnableWindow(hComboBaud, TRUE);
    EnableWindow(hBtnSimulate, TRUE);

    UpdateStatusBar("Desconectado.", 0);
}

/* ============================================================================
 * DoSend - Envia o conteudo do campo de texto pela porta serial (Tx)
 *
 * Le o texto digitado pelo usuario, transmite pela UART e exibe
 * uma confirmacao no terminal. Funciona tanto no modo real quanto
 * no modo simulacao (neste caso, apenas exibe o texto enviado).
 * ============================================================================ */
static void DoSend(void)
{
    char sendBuf[512] = {0};
    GetWindowTextA(hEditSend, sendBuf, sizeof(sendBuf));

    if (strlen(sendBuf) == 0) return;

    if (g_serial.isOpen) {
        /* Adiciona CR+LF ao final (padrao da maioria dos terminais seriais) */
        strcat(sendBuf, "\r\n");
        serial_write(&g_serial, sendBuf, (int)strlen(sendBuf));

        /* Exibe no terminal o que foi enviado */
        char display[600];
        snprintf(display, sizeof(display), "[TX] > %s", sendBuf);
        AppendToTerminal(display);
        logger_write(&g_logger, sendBuf);
    } else if (g_simMode) {
        /* No modo simulacao, exibe o comando enviado */
        char display[600];
        snprintf(display, sizeof(display), "[TX] > %s\r\n", sendBuf);
        AppendToTerminal(display);

        /* Simula uma resposta do microcontrolador */
        char response[256];
        snprintf(response, sizeof(response), "[MCU] ACK: Comando '%s' recebido\r\n", sendBuf);
        AppendToTerminal(response);
        logger_write(&g_logger, response);
    } else {
        AppendToTerminal("[AVISO] Nao conectado. Conecte uma porta ou ative o Simulador.\r\n");
    }

    /* Limpa o campo de envio */
    SetWindowTextA(hEditSend, "");
    SetFocus(hEditSend);
}

/* ============================================================================
 * ToggleSimulation - Liga/Desliga o modo de simulacao
 *
 * Quando ativado, inicia um timer do Windows (SetTimer) que dispara
 * a cada 1000ms, gerando dados de sensores simulados e adicionando
 * ao terminal. Isso e analogo a um timer de hardware em um
 * microcontrolador gerando interrupcoes periodicas para amostragem.
 * ============================================================================ */
static void ToggleSimulation(void)
{
    if (g_serial.isOpen) return; /* Nao permite simulacao com porta real aberta */

    if (!g_simMode) {
        /* Liga a simulacao */
        g_simMode = 1;
        simulator_init(&g_simulator);
        g_simulator.isRunning = 1;

        /* Inicia o logger */
        logger_start(&g_logger);

        /*
         * SetTimer - cria um timer que envia WM_TIMER a cada 1000ms.
         * Em um microcontrolador, seria equivalente a configurar um
         * Timer/Counter com prescaler para gerar interrupcoes a cada 1s.
         */
        SetTimer(hWndMain, ID_TIMER_SIM, 1000, NULL);

        AppendToTerminal("--- Modo Simulacao ATIVADO ---\r\n");
        AppendToTerminal("[SYS] Gerando telemetria de sensores a cada 1s...\r\n\r\n");

        SetWindowTextA(hBtnSimulate, "Parar Sim.");
        EnableWindow(hBtnConnect, FALSE);
        EnableWindow(hComboPort, FALSE);
        EnableWindow(hComboBaud, FALSE);
        EnableWindow(hBtnDisconnect, TRUE);

        UpdateStatusBar("Simulacao ativa  |  Amostras: 0  |  Log: Gravando", 0);
    } else {
        /* Desliga a simulacao */
        DoDisconnect();
    }
}

/* ============================================================================
 * AppendToTerminal - Adiciona texto ao final da caixa de texto do terminal
 *
 * Move o cursor para o final do conteudo existente, insere o novo texto
 * e forca o auto-scroll para que a ultima mensagem seja sempre visivel.
 *
 * Utiliza EM_SETSEL e EM_REPLACESEL — mensagens nativas do controle
 * Edit do Windows — para manipular o conteudo eficientemente sem
 * recarregar todo o buffer de texto.
 * ============================================================================ */
static void AppendToTerminal(const char *text)
{
    if (!hEditTerminal || !text) return;

    /* Move o cursor para o final do texto existente */
    int textLen = GetWindowTextLengthA(hEditTerminal);
    SendMessageA(hEditTerminal, EM_SETSEL, (WPARAM)textLen, (LPARAM)textLen);

    /* Insere o novo texto na posicao do cursor */
    SendMessageA(hEditTerminal, EM_REPLACESEL, FALSE, (LPARAM)text);

    /* Forca o scroll para a ultima linha */
    SendMessage(hEditTerminal, EM_SCROLLCARET, 0, 0);
}

/* ============================================================================
 * UpdateStatusBar - Atualiza o texto da barra de status inferior
 * ============================================================================ */
static void UpdateStatusBar(const char *text, COLORREF color)
{
    (void)color;
    if (hLabelStatus && text) {
        SetWindowTextA(hLabelStatus, text);
    }
}

/* ============================================================================
 * RxThreadFunc - Thread de Recepcao Serial em Segundo Plano
 *
 * Esta thread roda em paralelo com a thread principal (que gerencia a GUI).
 * Ela fica continuamente lendo a porta serial e, quando recebe dados,
 * envia uma mensagem customizada (WM_APPEND_TEXT) para a janela principal
 * para que o texto seja adicionado ao terminal de forma segura.
 *
 * CONCEITO IMPORTANTE para a disciplina:
 * Em um microcontrolador, a recepcao de dados UART e tipicamente tratada
 * por uma ISR (Interrupt Service Routine) que e chamada automaticamente
 * quando bytes chegam ao buffer do periferico. Aqui, a thread simula
 * esse comportamento: ela fica "esperando" por dados e, quando chegam,
 * notifica a aplicacao principal — exatamente como uma interrupcao
 * notificaria o firmware.
 *
 * A comunicacao entre threads via PostMessage e thread-safe, assim como
 * um flag de interrupcao sinalizado pela ISR e processado pelo super loop.
 * ============================================================================ */
static unsigned __stdcall RxThreadFunc(void *param)
{
    (void)param;
    char rxBuffer[SERIAL_RX_BUF];

    while (g_threadRun) {
        if (g_serial.isOpen) {
            int bytesRead = serial_read(&g_serial, rxBuffer, SERIAL_RX_BUF - 1);

            if (bytesRead > 0) {
                rxBuffer[bytesRead] = '\0';

                /*
                 * Aloca uma copia do texto para enviar para a thread da GUI.
                 * A thread da GUI sera responsavel por liberar essa memoria.
                 * Isso garante que os dados nao sejam sobrescritos antes
                 * de serem exibidos (conceito de buffer duplo / double buffering).
                 */
                char *textCopy = (char *)malloc(bytesRead + 1);
                if (textCopy) {
                    memcpy(textCopy, rxBuffer, bytesRead + 1);

                    /* Envia mensagem customizada para a janela principal */
                    PostMessage(hWndMain, WM_APPEND_TEXT, 0, (LPARAM)textCopy);
                }

                /* Grava no log */
                logger_write(&g_logger, rxBuffer);
            }
        }

        /* Pequeno delay para nao sobrecarregar a CPU (1ms) */
        Sleep(1);
    }

    return 0;
}
