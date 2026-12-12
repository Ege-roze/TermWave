@echo off
setlocal
powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0scripts\terminal-profile.ps1" -PickImage
if errorlevel 1 (
  echo Profil olusturulamadi. Yukaridaki hata mesajini paylas.
)
pause
