# ClosedRGB - One-click setup and HID probe (Windows)
# Run in PowerShell: Right-click -> Run with PowerShell
# Or: powershell -ExecutionPolicy Bypass -File setup_and_probe.ps1
#
# Needs: Git, CMake, Visual Studio Build Tools (C++ workload).
# The probe only reads from devices; it never writes to them.

$ErrorActionPreference = "Stop"

Write-Host "=== ClosedRGB HID Probe Setup ===" -ForegroundColor Cyan

foreach ($tool in @("git", "cmake")) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        Write-Host "$tool not found. Install it and run this again." -ForegroundColor Red
        exit 1
    }
}

# 1. Clone or update repo
$repoPath = "$env:USERPROFILE\ClosedRGB"
if (Test-Path $repoPath) {
    Write-Host "Repo already exists. Updating main..." -ForegroundColor Yellow
    Set-Location $repoPath
    git fetch origin main
    git checkout main
    git pull --ff-only origin main
} else {
    Write-Host "Cloning repo..." -ForegroundColor Yellow
    git clone https://github.com/Aggressivepillow/ClosedRGB.git $repoPath
    Set-Location $repoPath
}
Write-Host "Building commit:" -ForegroundColor Yellow
git log -1 --oneline

# 2. Configure and build only the probe (hidapi is downloaded automatically)
Write-Host "Building hid_probe..." -ForegroundColor Yellow
cmake -B build -DBUILD_GUI=OFF -DBUILD_TESTS=OFF
if ($LASTEXITCODE -ne 0) {
    Write-Host "CMake configure failed. Is the Visual Studio C++ workload installed?" -ForegroundColor Red
    exit 1
}
cmake --build build --target hid_probe --config Release
if ($LASTEXITCODE -ne 0) {
    Write-Host "Build failed. Copy the output above and share it." -ForegroundColor Red
    exit 1
}

# 3. Run the probe
Write-Host "`nRunning HID probe (close iCUE / GCC / Armoury Crate first)..." -ForegroundColor Green
$probe = Join-Path $repoPath "build\Release\hid_probe.exe"
if (-not (Test-Path $probe)) { $probe = Join-Path $repoPath "build\hid_probe.exe" }
& $probe

Write-Host "`nDone. Copy the output above and share it." -ForegroundColor Cyan
Write-Host "Repo location: $repoPath"
