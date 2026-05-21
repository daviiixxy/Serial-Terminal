@echo off
REM ================================================================
REM  build.bat - Script de Compilacao do Terminal Serial GUI
REM
REM  Compila todos os modulos do projeto em um unico executavel
REM  utilizando o compilador GCC (MinGW).
REM
REM  Flags de compilacao:
REM    -O2       : Otimizacao de velocidade
REM    -Wall     : Ativa todos os avisos do compilador
REM    -mwindows : Compila como aplicacao GUI (sem console visivel)
REM    -lcomctl32: Biblioteca de controles comuns do Windows
REM
REM  Uso: basta clicar duas vezes neste arquivo ou executar no terminal.
REM ================================================================

echo.
echo ============================================
echo   Terminal Serial - Build Script
echo   Microcontroladores e Processadores (UEA)
echo ============================================
echo.

echo [1/2] Compilando...
gcc -O2 -Wall -Wextra -IInc ^
    Src\main.c Src\serial.c Src\logger.c Src\simulator.c ^
    -o terminal_serial.exe ^
    -mwindows -lcomctl32 -lm

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [ERRO] Falha na compilacao! Verifique os erros acima.
    echo.
    pause
    exit /b 1
)

echo [2/2] Compilado com sucesso!
echo.
echo   Executavel: terminal_serial.exe
echo.
echo   Para executar, digite:  terminal_serial.exe
echo.
pause
