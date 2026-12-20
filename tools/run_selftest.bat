@echo off
echo === ClosedRGB self-test ===
echo.
echo Builds the latest ClosedRGB and tests it on your hardware.
echo The pump lights, then the motherboard I/O cover and chipset light, will flash red, green, blue and white.
echo Close iCUE first.
echo.
pause
powershell -ExecutionPolicy Bypass -File "%~dp0run_selftest.ps1"
echo.
pause
