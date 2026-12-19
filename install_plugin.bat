@echo off
setlocal
set "SRC=%~dp0gta-donation-hud\bin\64bit\gta-donation-hud.dll"
if not exist "%SRC%" set "SRC=%~dp0dist\gta-donation-hud.dll"
if not exist "%SRC%" (
  echo [ERROR] gta-donation-hud.dll not found.
  pause
  exit /b 1
)

set "TARGET=%ProgramData%\obs-studio\plugins\gta-donation-hud\bin\64bit"
if not exist "%TARGET%" mkdir "%TARGET%"
copy /Y "%SRC%" "%TARGET%\gta-donation-hud.dll"
if errorlevel 1 (
  echo [ERROR] Failed to copy gta-donation-hud.dll. Close OBS Studio and try running as Administrator.
  pause
  exit /b 1
)

echo [OK] Installed to: %TARGET%\gta-donation-hud.dll
echo Restart OBS Studio and add "GTA Donation HUD" via Sources -^> +.
pause
