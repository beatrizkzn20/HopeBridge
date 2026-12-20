@echo off
setlocal
cd /d "%~dp0"
set "MSYS2_SHELL=C:\msys64\msys2_shell.cmd"
if not exist "%MSYS2_SHELL%" (
  echo Nao encontrei C:\msys64\msys2_shell.cmd.
  echo Instale ou ajuste o caminho do MSYS2 UCRT64 em CRIAR_HOPEBRIDGE_UNICO.bat.
  pause
  exit /b 1
)
"%MSYS2_SHELL%" -ucrt64 -defterm -no-start -here -c "bash scripts/build_single_exe.sh"
if errorlevel 1 (
  echo.
  echo A criacao do executavel unico falhou. Leia a mensagem acima.
  pause
  exit /b 1
)
echo.
echo Executavel pronto em dist\HopeBridge.exe (com icone HopeBridge)
pause
