@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" %*
if errorlevel 1 (
  echo.
  echo Derleme tamamlanamadi. Yukaridaki hata mesajini paylas.
  pause
  exit /b 1
)
echo.
echo Hazir. TermWave.cmd ile acabilirsin.
pause
