# ClosedRGB - RAM lighting test (Windows)
# Run: double-click run_ram_test.bat
#
# Builds the latest ClosedRGB, then asks Windows for Administrator rights
# (needed by PawnIO) for one command: ClosedRGB_CLI --ram-test. It lights the
# RAM sticks red, green, blue, white, then a per-LED pattern, then hands them
# back to their own effect. It writes only to the ENE lighting chips at
# 0x70-0x73 (approved by the owner), never to the SPD chip (0x50-0x57), and
# saves nothing on the sticks. Needs PawnIO installed (https://pawnio.eu).

$ErrorActionPreference = "Stop"
Write-Host "=== ClosedRGB RAM lighting test ===" -ForegroundColor Cyan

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

$report = Join-Path $env:APPDATA "ClosedRGB\ram-test.txt"
if (Test-Path $report) { Remove-Item $report -Force }

Write-Host "`nWindows will ask for Administrator rights (PawnIO needs them). Watch the RAM: red, green, blue, white, then purple/white/baby blue." -ForegroundColor Yellow
try {
    $p = Start-Process -FilePath $cli -ArgumentList "--ram-test" -Verb RunAs -Wait -PassThru -WindowStyle Hidden
} catch {
    Write-Host "Administrator rights were not given; nothing was changed." -ForegroundColor Red
    exit 1
}

Write-Host ""
if (Test-Path $report) {
    Get-Content $report
} else {
    Write-Host "No report was written ($report)." -ForegroundColor Red
}
switch ($p.ExitCode) {
    0 { Write-Host "`nThe test ran. Did each stick show red, green, blue, white, then purple/white/baby blue?" -ForegroundColor Green }
    3 { Write-Host "`nNo supported RAM lighting controller; nothing was changed." -ForegroundColor Yellow }
    default { Write-Host "`nThe test did not finish (see above)." -ForegroundColor Red }
}
Write-Host "Copy everything above and paste it to Claude, with what the RAM showed."
