@echo off
rem ClosedRGB release: start the saved lighting at every login.
rem Copies ClosedRGB_Background.exe, ClosedRGB_GUI.exe and the PawnIO modules to
rem %ProgramFiles%\ClosedRGB and registers the elevated "ClosedRGB" task
rem (Administrator rights are what PawnIO needs for the RAM). One UAC prompt.
rem Installs the PawnIO driver from tools\PawnIO_setup.exe if this PC has none.
rem Save your lighting first: ClosedRGB_GUI.exe "Save as startup lighting",
rem or ClosedRGB_CLI.exe ... --save.
setlocal
rem A source code copy has this file but none of the programs around it.
if not exist "%~dp0ClosedRGB_Background.exe" (
    echo ClosedRGB_Background.exe is not next to this install.bat, so nothing was installed.
    echo If Windows Security removed it, restore it from Protection history, or unzip the release again.
    echo Otherwise download the zip from https://github.com/Aggressivepillow/ClosedRGB/releases,
    echo unzip it and run the install.bat inside.
    pause
    exit /b 1
)
set "CRGB_USER=%USERDOMAIN%\%USERNAME%"
echo This will change your PC:
echo   - copy ClosedRGB to "%ProgramFiles%\ClosedRGB"
echo   - add a "ClosedRGB" scheduled task that runs it as Administrator at every login
echo   - install the PawnIO driver, if it is not installed yet
echo uninstall.bat undoes the first two. Close this window now to change nothing.
pause
powershell -NoProfile -ExecutionPolicy Bypass -Command "$p = Start-Process powershell -Verb RunAs -Wait -PassThru -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','\"%~dp0tools\startup_task.ps1\"','-Source','\"%~dp0.\"','-User','\"%CRGB_USER%\"'; if (-not $p) { exit 1 }; exit $p.ExitCode"
set "RESULT=%ERRORLEVEL%"
set "OK="
if "%RESULT%"=="0" set "OK=1"
if "%RESULT%"=="2" set "OK=1"
if "%RESULT%"=="3010" set "OK=1"
if not defined OK (
    echo Install failed or was cancelled.
) else (
    echo ClosedRGB is installed and running. It will start at every login.
    if exist "%~dp0headless" (
        echo Its controls are in Dreamview.
        rem What an older source-code install left for this user.
        del /q "%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup\ClosedRGB.lnk" 2>nul
        rmdir /s /q "%LOCALAPPDATA%\Programs\ClosedRGB" 2>nul
    ) else (
        echo Click its icon in the taskbar's notification area to open the window.
    )
)
if "%RESULT%"=="3010" echo Restart Windows to finish installing PawnIO, which the RAM lighting needs.
if "%RESULT%"=="2" echo PawnIO could not be installed, so RAM lighting and the CPU temperature are off. Get it from https://pawnio.eu
pause
