@echo off
echo === ClosedRGB HID Probe ===
echo.
echo This will clone the repo (if needed) and try to run the HID probe.
echo Close iCUE, Gigabyte Control Center, and Armoury Crate first.
echo.
pause

powershell -ExecutionPolicy Bypass -File "%~dp0setup_and_probe.ps1"

echo.
echo Done. Press any key to exit.
pause
