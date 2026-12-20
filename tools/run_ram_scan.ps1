# ClosedRGB - read-only RAM lighting scan (Windows)
# Run: double-click run_ram_scan.bat
#
# Builds the latest ClosedRGB, then asks Windows for Administrator rights
# (needed by PawnIO) for one command: ClosedRGB_CLI --ram-scan. It only READS
# the RAM's SMBus, looking for the G.Skill ENE lighting chips; it writes
# nothing and never touches the SPD chip (addresses 0x50-0x57).
# Needs PawnIO installed (https://pawnio.eu).

$ErrorActionPreference = "Stop"
Write-Host "=== ClosedRGB RAM scan (read-only) ===" -ForegroundColor Cyan

foreach ($tool in @("git", "cmake")) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        Write-Host "$tool not found. Install it and run this again." -ForegroundColor Red
        exit 1
    }
}

$repoPath = "$env:USERPROFILE\ClosedRGB"
if (Test-Path $repoPath) {
    Set-Location $repoPath
    git fetch origin main
    git checkout main
    git pull --ff-only origin main
    if ($LASTEXITCODE -ne 0) { Write-Host "Could not update the code (local changes?)." -ForegroundColor Red; exit 1 }
} else {
    git clone https://github.com/Aggressivepillow/ClosedRGB.git $repoPath
    Set-Location $repoPath
}
Write-Host "Using commit:" -ForegroundColor Yellow
git log -1 --oneline

cmake -B build -DBUILD_GUI=OFF -DBUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { Write-Host "CMake configure failed." -ForegroundColor Red; exit 1 }
cmake --build build --config Release --target ClosedRGB_CLI
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed." -ForegroundColor Red; exit 1 }

$cli = Join-Path $repoPath "build\Release\ClosedRGB_CLI.exe"
if (-not (Test-Path $cli)) { Write-Host "Built program not found." -ForegroundColor Red; exit 1 }

$report = Join-Path $env:APPDATA "ClosedRGB\ram-scan.txt"
if (Test-Path $report) { Remove-Item $report -Force }

Write-Host "`nWindows will ask for Administrator rights for the scan (PawnIO needs them)." -ForegroundColor Yellow
try {
    $p = Start-Process -FilePath $cli -ArgumentList "--ram-scan" -Verb RunAs -Wait -PassThru -WindowStyle Hidden
} catch {
    Write-Host "Administrator rights were not given; nothing was scanned." -ForegroundColor Red
    exit 1
}

Write-Host ""
if (Test-Path $report) {
    Get-Content $report
} else {
    Write-Host "No report was written ($report)." -ForegroundColor Red
}
switch ($p.ExitCode) {
    0 { Write-Host "`nRESULT: RAM lighting controllers found." -ForegroundColor Green }
    3 { Write-Host "`nRESULT: no RAM lighting controllers found." -ForegroundColor Yellow }
    default { Write-Host "`nRESULT: the scan could not run (see above)." -ForegroundColor Red }
}
Write-Host "Copy everything above and paste it to Claude."
