@echo off
setlocal
set "Profile=HKCU\Software\FreeMagic\KeyboardA1843"
reg add "%Profile%" /v CloseDriverOnSleep /t REG_DWORD /d 1 /f >nul || exit /b 1
reg add "%Profile%" /v WakeRecovery /t REG_DWORD /d 1 /f >nul || exit /b 1
reg add "%Profile%" /v BatterySaver /t REG_DWORD /d 17 /f >nul || exit /b 1
start "" "%ProgramFiles%\Free Magic A1843\FreeMagic.exe" --tray
timeout /t 4 /nobreak >nul
(echo FM_BEFORE_HIBERNATE & tasklist /fi "imagename eq FreeMagic.exe") >COM1
shutdown /h
