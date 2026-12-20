@echo off
echo === ClosedRGB self-test ===
echo.
echo Builds the latest ClosedRGB and tests it on your hardware.
echo The Corsair-connected lights (your pump) will flash red, green, blue and white.
echo Close iCUE first.
echo.
pause
powershell -ExecutionPolicy Bypass -File "%~dp0run_selftest.ps1"
echo.
pause
