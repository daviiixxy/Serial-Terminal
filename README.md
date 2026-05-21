# Terminal Serial — Aplicação Desktop em C (Win32 API)

> **Disciplina:** Microcontroladores e Processadores — UEA  
> **Autor:** Paulo Davi  
> **Linguagem:** C   
> **Plataforma:** Windows (API nativa Win32)

---

## Sobre o Projeto

Aplicação desktop nativa para Windows que funciona como um **Terminal Serial** com interface gráfica (GUI), permitindo comunicação bidirecional com microcontroladores (Arduino, ESP32, STM32, etc.) via porta COM (UART).

O programa foi desenvolvido inteiramente em **C puro** utilizando apenas a **API Win32 (`windows.h`)**, sem nenhuma biblioteca externa, resultando em um executável leve (~300 KB) e de inicialização instantânea.

### Funcionalidades

- **Detecção automática de portas COM** — Busca portas ativas no registro do Windows
- **Configuração de Baud Rate** — Suporte a velocidades de 4800 até 921600 bps
- **Terminal de Recepção (Rx)** — Exibe dados recebidos do microcontrolador em tempo real com auto-scroll
- **Envio de Comandos (Tx)** — Campo de texto para transmitir comandos ao dispositivo
- **Modo Simulador** — Gera telemetria de sensores simulados (temperatura, umidade, ADC) para demonstrações sem hardware
- **Data Logging** — Gravação automática de todas as mensagens em arquivo `.log` com timestamps em milissegundos
- **Interface Dark Mode** — Tema escuro com fonte monoespaçada (Consolas) para melhor legibilidade
- **Multithread** — Thread dedicada para leitura serial em segundo plano, mantendo a GUI 100% responsiva

---

## Estrutura do Projeto

```
App/
├── Src/
│   ├── main.c              # Interface GUI Win32 (janela, botões, terminal, thread Rx)
│   ├── serial.c            # Módulo de comunicação serial (Win32 COM Port API)
│   ├── logger.c            # Módulo de data logging (gravação em arquivo com timestamps)
│   └── simulator.c         # Simulador de telemetria de sensores
├── Inc/
│   ├── serial.h            # Cabeçalhos da serial
│   ├── logger.h            # Cabeçalhos do logger
│   └── simulator.h         # Cabeçalhos do simulador
├── led_serial.ino      # Sketch Arduino Mega para teste (liga/desliga LED via serial)
├── build.bat           # Script de compilação (GCC/MinGW)
├── terminal_serial.exe # Executável compilado
├── logs/               # Pasta de logs gerados automaticamente
└── README.md           # Este arquivo
```

---

## Compilação

### Pré-requisitos

- **GCC (MinGW)** instalado e no PATH do sistema

### Compilar

Basta executar o script `build.bat` ou rodar diretamente no terminal:

```bash
gcc -O2 -Wall -Wextra -IInc Src\main.c Src\serial.c Src\logger.c Src\simulator.c -o terminal_serial.exe -mwindows -lcomctl32 -lm
```

---

## Como Usar

### 1. Com Hardware Real (Arduino Mega, ESP32, etc.)

1. Grave o sketch `led_serial.ino` no Arduino Mega (ou adapte para sua placa)
2. Conecte a placa ao computador via USB
3. Execute `terminal_serial.exe`
4. Selecione a **Porta COM** e **Baud Rate** (115200)
5. Clique em **Conectar**
6. Digite `ON` ou `OFF` no campo de envio para controlar o LED

### 2. Sem Hardware (Modo Simulação)

1. Execute `terminal_serial.exe`
2. Clique no botão **Simulador**
3. O terminal começará a exibir dados simulados de sensores a cada 1 segundo
4. Os dados são salvos automaticamente na pasta `logs/`

---

## Relação com a Disciplina

| Conceito da Disciplina | Implementação no Projeto |
|---|---|
| **Comunicação UART/Serial** | Abertura e configuração de portas COM via `DCB` (Data Communication Block) do Windows, equivalente à configuração de registradores UART em microcontroladores |
| **Interrupções e Concorrência** | Thread de recepção em segundo plano simula o comportamento de uma ISR (Interrupt Service Routine) de UART |
| **Periféricos de E/S** | Controle de LED via comandos seriais (GPIO como saída digital) |
| **Registradores de Configuração** | Estrutura `DCB` configura Baud Rate, bits de dados, paridade e stop bits — análogo aos registradores `UBRRn`, `UCSRnB` e `UCSRnC` do ATmega |
| **Buffers e FIFO** | Buffer circular de recepção e transmissão, similar ao FIFO do hardware UART |
| **Temporização (Timers)** | `SetTimer` do Windows para amostragem periódica no simulador, análogo a Timer/Counter com prescaler |
| **Data Logging** | Gravação em arquivo com timestamps, similar a sistemas embarcados com cartão SD |

---

## Licença

Projeto acadêmico — uso educacional.
