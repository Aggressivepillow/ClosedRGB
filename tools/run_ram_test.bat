@echo off
echo === ClosedRGB RAM lighting test ===
echo.
echo Builds the latest ClosedRGB and lights your RAM: red, green, blue, white,
echo then purple/white/baby blue per LED, then back to the RAM's own effect.
echo Nothing is saved on the sticks. Windows will ask for Administrator rights
echo once (PawnIO needs them).
echo.
pause
powershell -ExecutionPolicy Bypass -File "%~dp0run_ram_test.ps1"
echo.
pause
