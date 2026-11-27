@echo off
setlocal
title Criar pacote Biegai Osnildo
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0deployment\criar_pacote_windows.ps1"
if errorlevel 1 (
    echo.
    echo O pacote nao foi criado. Leia a mensagem acima.
    pause
)
endlocal
