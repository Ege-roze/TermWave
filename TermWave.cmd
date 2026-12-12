@echo off
setlocal
cd /d "%~dp0"
if exist "%~dp0bin\termwave.exe" (
  "%~dp0bin\termwave.exe" %*
  if errorlevel 1 pause
  exit /b
)
echo Once build.cmd dosyasini calistir. Ardindan TermWave.cmd ile ac.
pause
