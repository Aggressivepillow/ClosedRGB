@echo off
rem ClosedRGB release: start the saved lighting at every login.
rem Copies ClosedRGB_Background.exe, ClosedRGB_GUI.exe and the PawnIO modules to
rem %ProgramFiles%\ClosedRGB and registers the elevated "ClosedRGB" task
rem (Administrator rights are what PawnIO needs for the RAM). One UAC prompt.
rem Save your lighting first: ClosedRGB_GUI.exe "Save as startup lighting",
rem or ClosedRGB_CLI.exe ... --save.
setlocal
set "CRGB_USER=%USERDOMAIN%\%USERNAME%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$p = Start-Process powershell -Verb RunAs -Wait -PassThru -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','\"%~dp0tools\startup_task.ps1\"','-Source','\"%~dp0.\"','-User','\"%CRGB_USER%\"'; exit $p.ExitCode"
if errorlevel 1 (
    echo Install failed or was cancelled.
) else (
    echo ClosedRGB is installed and running. It will start at every login.
    echo Click its icon in the taskbar's notification area to open the window.
)
pause
