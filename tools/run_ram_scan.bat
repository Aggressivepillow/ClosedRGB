@echo off
echo === ClosedRGB RAM scan (read-only) ===
echo.
echo Builds the latest ClosedRGB and looks for your RAM's lighting chips.
echo It only reads; nothing is written to the RAM. Windows will ask for
echo Administrator rights once (PawnIO needs them).
echo.
pause
powershell -ExecutionPolicy Bypass -File "%~dp0run_ram_scan.ps1"
echo.
pause
