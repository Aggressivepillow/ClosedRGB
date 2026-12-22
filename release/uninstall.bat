@echo off
rem ClosedRGB release: stop it, remove the "ClosedRGB" task and %ProgramFiles%\ClosedRGB.
rem Your settings in %APPDATA%\ClosedRGB are kept, and so is PawnIO, which other
rem programs may use (remove it in Windows Settings, Apps). One UAC prompt.
powershell -NoProfile -ExecutionPolicy Bypass -Command "$p = Start-Process powershell -Verb RunAs -Wait -PassThru -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','\"%~dp0tools\startup_task.ps1\"','-Remove'; if (-not $p) { exit 1 }; exit $p.ExitCode"
if errorlevel 1 (echo Uninstall failed or was cancelled.) else (echo ClosedRGB startup removed.)
pause
