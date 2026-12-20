# ClosedRGB - restore your lighting every time you log in to Windows.
# Run: double-click install_startup.bat (or remove_startup.bat to undo), or
#      powershell -ExecutionPolicy Bypass -File install_startup.ps1 [-Remove]
#
# What it does:
#   1. Gets/updates the code in %USERPROFILE%\ClosedRGB and builds it.
#   2. Asks for the theme (pump fade, motherboard/fan/GPU slow circle) or one
#      colour for everything, and saves it as the startup lighting.
#   3. Copies ClosedRGB_Background.exe (no window) to
#      %LOCALAPPDATA%\Programs\ClosedRGB and adds a shortcut to it in your
#      Startup folder, then starts it now.
# No admin rights needed. Pump/fan safety is unchanged: every Commander port
# stays at fixed 100%.

param([switch]$Remove)
$ErrorActionPreference = "Stop"

$installDir = Join-Path $env:LOCALAPPDATA "Programs\ClosedRGB"
$exeName = "ClosedRGB_Background.exe"
$shortcut = Join-Path ([Environment]::GetFolderPath("Startup")) "ClosedRGB.lnk"

function Stop-Background {
    Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Milliseconds 500
}

if ($Remove) {
    Write-Host "=== Removing ClosedRGB from Windows startup ===" -ForegroundColor Cyan
    Stop-Background
    if (Test-Path $shortcut) { Remove-Item $shortcut -Force }
    if (Test-Path $installDir) { Remove-Item $installDir -Recurse -Force }
    Write-Host "Done. ClosedRGB will no longer start at login." -ForegroundColor Green
    exit 0
}

Write-Host "=== ClosedRGB: restore lighting at Windows startup ===" -ForegroundColor Cyan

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
cmake --build build --config Release --target ClosedRGB_CLI ClosedRGB_Background
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed." -ForegroundColor Red; exit 1 }

$cli = Join-Path $repoPath "build\Release\ClosedRGB_CLI.exe"
$bg = Join-Path $repoPath "build\Release\$exeName"
if (-not (Test-Path $cli) -or -not (Test-Path $bg)) { Write-Host "Built files not found." -ForegroundColor Red; exit 1 }

Stop-Background

# Pick and save the lighting.
Write-Host ""
Write-Host "Lighting:" -ForegroundColor Yellow
Write-Host "  1) Theme: pump fades white -> purple -> turquoise (15 s loop);"
Write-Host "     motherboard, fan and GPU lights slowly circle purple, white, baby blue at 60%"
Write-Host "  2) One colour for everything"
$choice = Read-Host "Pick 1 or 2 (Enter = 1)"
if ($choice -eq "2") {
    while ($true) {
        $color = Read-Host "Colour as hex, e.g. #FFFFFF white, #FF0000 red, #8000FF purple (Enter = #FFFFFF)"
        if ([string]::IsNullOrWhiteSpace($color)) { $color = "#FFFFFF" }
        & $cli --device all --color $color --save
        if ($LASTEXITCODE -eq 0) { break }
        Write-Host "That is not a hex colour. Try again." -ForegroundColor Red
    }
} else {
    & $cli --device all --color "#8000FF" `
           --device commander --fade "#FFFFFF,#8000FF,#40E0D0:15" `
           --device x870e --brightness 60 --spin "#8000FF,#FFFFFF,#89CFF0:15" `
           --save
    if ($LASTEXITCODE -ne 0) { Write-Host "Could not save the lighting." -ForegroundColor Red; exit 1 }
}

# Install a copy (so rebuilding never hits a running exe) and the shortcut.
New-Item -ItemType Directory -Force -Path $installDir | Out-Null
Copy-Item $bg (Join-Path $installDir $exeName) -Force
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut($shortcut)
$lnk.TargetPath = Join-Path $installDir $exeName
$lnk.WorkingDirectory = $installDir
$lnk.Description = "ClosedRGB: restore lighting"
$lnk.Save()

Start-Process -FilePath (Join-Path $installDir $exeName)
Start-Sleep -Seconds 13
if (Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue) {
    Write-Host "`nDONE. ClosedRGB is running and will start at every login." -ForegroundColor Green
} else {
    Write-Host "`nClosedRGB did not stay running. Log:" -ForegroundColor Red
}
Write-Host "Log: $env:APPDATA\ClosedRGB\background.log"
Write-Host "To change the lighting, run install_startup.bat again. To undo, run remove_startup.bat."
