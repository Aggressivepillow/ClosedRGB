# ClosedRGB - One-click setup and HID probe (Windows)
# Run in PowerShell: Right-click -> Run with PowerShell
# Or: powershell -ExecutionPolicy Bypass -File setup_and_probe.ps1

$ErrorActionPreference = "Stop"

Write-Host "=== ClosedRGB HID Probe Setup ===" -ForegroundColor Cyan

# 1. Clone or update repo
$repoPath = "$env:USERPROFILE\ClosedRGB"
if (Test-Path $repoPath) {
    Write-Host "Repo already exists. Pulling latest..." -ForegroundColor Yellow
    Set-Location $repoPath
    git pull
} else {
    Write-Host "Cloning repo..." -ForegroundColor Yellow
    git clone https://github.com/Aggressivepillow/ClosedRGB.git $repoPath
    Set-Location $repoPath
}

# 2. Check for a C++ compiler
$compiler = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $compiler) {
    Write-Host "g++ not found. Install MinGW or Visual Studio Build Tools." -ForegroundColor Red
    Write-Host "You can still open the project in Visual Studio or CLion." -ForegroundColor Yellow
    Write-Host "Repo is at: $repoPath"
    exit 1
}

# 3. Build the probe
Write-Host "Building hid_probe..." -ForegroundColor Yellow
Set-Location "$repoPath\tools"

# Try to compile. Adjust the hidapi library name if needed.
g++ -o hid_probe.exe hid_probe.cpp -lhidapi 2>$null
if ($LASTEXITCODE -ne 0) {
    Write-Host "Build failed. You may need to install hidapi or adjust the link flag." -ForegroundColor Red
    Write-Host "Try: g++ -o hid_probe.exe hid_probe.cpp -lhidapi-hidraw" -ForegroundColor Yellow
    exit 1
}

# 4. Run the probe
Write-Host "`nRunning HID probe (close iCUE / GCC / Armoury Crate first)..." -ForegroundColor Green
.\hid_probe.exe

Write-Host "`nDone. Copy the output above and share it." -ForegroundColor Cyan
Write-Host "Repo location: $repoPath"
