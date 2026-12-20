# ClosedRGB - One-click build + hardware self-test (Windows)
# Run: double-click run_selftest.bat, or
#      powershell -ExecutionPolicy Bypass -File run_selftest.ps1
#
# Needs: Git, CMake, Visual Studio Build Tools (C++ workload).
# The test drives the Corsair Commander Core XT lighting (red, green, blue,
# white), checks fans are spinning and saved at fixed 100%, reads the probe,
# then returns the Commander to its own hardware mode.

$ErrorActionPreference = "Stop"
Write-Host "=== ClosedRGB self-test ===" -ForegroundColor Cyan

foreach ($tool in @("git", "cmake")) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        Write-Host "$tool not found. Install it and run this again." -ForegroundColor Red
        exit 1
    }
}

if (Get-Process -Name "iCUE" -ErrorAction SilentlyContinue) {
    Write-Host "iCUE is running. Close it first (it blocks the Commander)." -ForegroundColor Red
    exit 1
}

$repoPath = "$env:USERPROFILE\ClosedRGB"
if (Test-Path $repoPath) {
    Set-Location $repoPath
    git fetch origin main
    git checkout main
    git pull --ff-only origin main
} else {
    git clone https://github.com/Aggressivepillow/ClosedRGB.git $repoPath
    Set-Location $repoPath
}
Write-Host "Testing commit:" -ForegroundColor Yellow
git log -1 --oneline

cmake -B build -DBUILD_GUI=OFF -DBUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { Write-Host "CMake configure failed." -ForegroundColor Red; exit 1 }
cmake --build build --config Release --target ClosedRGB_CLI ClosedRGB_Tests
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed." -ForegroundColor Red; exit 1 }

Write-Host "`n--- Unit tests ---" -ForegroundColor Yellow
ctest --test-dir build -C Release --output-on-failure
$unit = $LASTEXITCODE

Write-Host "`n--- Hardware self-test (watch the pump, then the motherboard lights) ---" -ForegroundColor Yellow
# The startup copy of ClosedRGB (install_startup.bat) would fight the test for
# the devices: pause it, and start it again afterwards.
$bgExe = Join-Path $env:LOCALAPPDATA "Programs\ClosedRGB\ClosedRGB_Background.exe"
$bgWasRunning = [bool](Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue)
if ($bgWasRunning) {
    Write-Host "Pausing the startup copy of ClosedRGB during the test." -ForegroundColor Yellow
    Get-Process -Name "ClosedRGB_Background" | Stop-Process -Force
    Start-Sleep -Seconds 1
}
$cli = Join-Path $repoPath "build\Release\ClosedRGB_CLI.exe"
if (-not (Test-Path $cli)) { $cli = Join-Path $repoPath "build\ClosedRGB_CLI.exe" }
& $cli --selftest --live
$hw = $LASTEXITCODE
if ($bgWasRunning -and (Test-Path $bgExe)) {
    Start-Process -FilePath $bgExe
    Write-Host "Startup copy of ClosedRGB restarted (your saved colour returns in ~10 s)." -ForegroundColor Yellow
}

Write-Host ""
if ($unit -eq 0 -and $hw -eq 0) {
    Write-Host "ALL PASSED" -ForegroundColor Green
} else {
    Write-Host "SOMETHING FAILED - copy the output above and share it." -ForegroundColor Red
}
Write-Host "Report: $env:APPDATA\ClosedRGB\selftest-report.txt"
