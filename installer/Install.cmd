@echo off
setlocal
if exist "%~dp0FreeMagicSetup.exe" (
    start "" /wait "%~dp0FreeMagicSetup.exe"
    exit /b
)
set "FreeMagicMode="
if exist "%~dp0Driver\FreeMagic-Test.cer" set "FreeMagicMode=-Lab"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0Setup.ps1" %FreeMagicMode%
set "FreeMagicResult=%ERRORLEVEL%"
if "%FreeMagicResult%"=="3010" echo Restart Windows to complete the driver change.
if not "%FreeMagicResult%"=="0" if not "%FreeMagicResult%"=="3010" echo Free Magic setup failed with code %FreeMagicResult%.
pause
exit /b %FreeMagicResult%
