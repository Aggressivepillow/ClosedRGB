@echo off
echo === ClosedRGB: restore lighting at Windows startup ===
echo.
echo Builds ClosedRGB, asks for a colour, and starts it at every login.
echo Windows asks once for Administrator rights, so the RAM lighting is included.
echo Close iCUE first.
echo.
pause
powershell -ExecutionPolicy Bypass -File "%~dp0install_startup.ps1"
echo.
pause
