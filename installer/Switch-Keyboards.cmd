@echo off
setlocal
if not exist "%~dp0Switch-Keyboards.ps1" (
    echo Switch-Keyboards.ps1 was not found next to this launcher.
    pause
    exit /b 2
)
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0Switch-Keyboards.ps1" %*
set "SwitchResult=%ERRORLEVEL%"
if not "%SwitchResult%"=="0" pause
exit /b %SwitchResult%
