# ClosedRGB - restore your lighting every time you log in to Windows.
# Run: double-click install_startup.bat (or remove_startup.bat to undo), or
#      powershell -ExecutionPolicy Bypass -File install_startup.ps1 [-Remove]
#
# What it does:
#   1. Gets/updates the code in %USERPROFILE%\ClosedRGB and builds it.
#   2. Asks for the theme (pump fade, motherboard/fan/GPU slow circle) or one
#      colour for everything, and saves it as the startup lighting.
#   3. Asks once for Administrator rights (UAC) and, through startup_task.ps1,
#      installs ClosedRGB_Background.exe (no window) to
#      %ProgramFiles%\ClosedRGB with a scheduled task that starts it at login
#      as Administrator, installs PawnIO if it is missing, then starts it
#      now. Administrator rights are needed for the RAM (PawnIO SMBus); the motherboard and pump work without.
#      If you say No to the prompt, it falls back to the old Startup-folder
#      shortcut (no admin, RAM not controlled).
# Pump/fan safety is unchanged: every Commander port stays at fixed 100%.

param([switch]$Remove)
$ErrorActionPreference = "Stop"

$installDir = Join-Path $env:LOCALAPPDATA "Programs\ClosedRGB"
$exeName = "ClosedRGB_Background.exe"
$shortcut = Join-Path ([Environment]::GetFolderPath("Startup")) "ClosedRGB.lnk"

$taskScript = Join-Path $PSScriptRoot "startup_task.ps1"

function Stop-Background {
    # A copy started by the Administrator task cannot be stopped from here;
    # startup_task.ps1 stops that one.
    Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue |
        Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 500
}

function Remove-OldShortcut {
    if (Test-Path $shortcut) { Remove-Item $shortcut -Force }
    if (Test-Path $installDir) { Remove-Item $installDir -Recurse -Force -ErrorAction SilentlyContinue }
}

# Runs startup_task.ps1 as Administrator. Returns its exit code (listed there),
# or 1 if the UAC prompt was declined.
function Invoke-TaskScript([string[]]$taskArgs) {
    $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$taskScript`"") + $taskArgs
    try {
        $p = Start-Process -FilePath "powershell.exe" -ArgumentList $argList -Verb RunAs -Wait -PassThru
        return $p.ExitCode
    } catch {
        return 1
    }
}

$taskExists = $null -ne (Get-ScheduledTask -TaskName "ClosedRGB" -ErrorAction SilentlyContinue)

if ($Remove) {
    Write-Host "=== Removing ClosedRGB from Windows startup ===" -ForegroundColor Cyan
    Stop-Background
    Remove-OldShortcut
    if ($taskExists) {
        Write-Host "Windows will ask for Administrator rights to remove the login task." -ForegroundColor Yellow
        if ((Invoke-TaskScript @("-Remove")) -ne 0) {
            Write-Host "Could not remove the ClosedRGB task (prompt declined?). Run this again." -ForegroundColor Red
            exit 1
        }
    }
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

cmake -B build -DBUILD_GUI=ON -DBUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { Write-Host "CMake configure failed." -ForegroundColor Red; exit 1 }
cmake --build build --config Release --target ClosedRGB_CLI ClosedRGB_Background ClosedRGB_GUI
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed." -ForegroundColor Red; exit 1 }

$cli = Join-Path $repoPath "build\Release\ClosedRGB_CLI.exe"
$bg = Join-Path $repoPath "build\Release\$exeName"
if (-not (Test-Path $cli) -or -not (Test-Path $bg)) { Write-Host "Built files not found." -ForegroundColor Red; exit 1 }

Stop-Background

# Pick and save the lighting.
Write-Host ""
Write-Host "Lighting:" -ForegroundColor Yellow
Write-Host "  1) Theme: pump fades white -> purple -> turquoise (15 s loop);"
Write-Host "     fan and GPU lights (35%), chipset (100%) and RAM (20%) slowly circle purple, white, baby blue"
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
           --device aorus --brightness 35 --spin "#8000FF,#FFFFFF,#89CFF0:15" `
           --device onboard --brightness 100 --spin "#8000FF,#FFFFFF,#89CFF0:15" `
           --device dram --brightness 20 --spin "#8000FF,#FFFFFF,#89CFF0:15" `
           --save
    if ($LASTEXITCODE -ne 0) { Write-Host "Could not save the lighting." -ForegroundColor Red; exit 1 }
}

# Preferred: Administrator login task (needed for the RAM). One UAC prompt.
Write-Host ""
Write-Host "Windows will now ask for Administrator rights, so ClosedRGB can also set the RAM" -ForegroundColor Yellow
Write-Host "lighting at each login. Say No to skip the RAM (everything else still works)." -ForegroundColor Yellow
$user = "$env:USERDOMAIN\$env:USERNAME"
$buildDir = Split-Path $bg
$taskResult = Invoke-TaskScript @("-Source", "`"$buildDir`"", "-User", "`"$user`"")
if ($taskResult -in 0, 2, 3010) {
    Remove-OldShortcut
    $mode = "task"
} else {
    Write-Host "No Administrator rights: using a Startup-folder shortcut instead (RAM not controlled)." -ForegroundColor Yellow
    # Install a copy (so rebuilding never hits a running exe) and the shortcut.
    New-Item -ItemType Directory -Force -Path $installDir | Out-Null
    Copy-Item $bg (Join-Path $installDir $exeName) -Force
    Copy-Item (Join-Path $buildDir "ClosedRGB_GUI.exe") $installDir -Force  # opened from the tray icon
    $shell = New-Object -ComObject WScript.Shell
    $lnk = $shell.CreateShortcut($shortcut)
    $lnk.TargetPath = Join-Path $installDir $exeName
    $lnk.WorkingDirectory = $installDir
    $lnk.Description = "ClosedRGB: restore lighting"
    $lnk.Save()
    Start-Process -FilePath (Join-Path $installDir $exeName)
    $mode = "shortcut"
}

Start-Sleep -Seconds 13
if (Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue) {
    Write-Host "`nDONE. ClosedRGB is running and will start at every login." -ForegroundColor Green
    if ($mode -eq "task" -and $taskResult -eq 0) { Write-Host "It runs as Administrator, so the RAM lighting is included." }
    if ($taskResult -eq 3010) { Write-Host "Restart Windows to finish installing PawnIO (RAM lighting)." -ForegroundColor Yellow }
    if ($taskResult -eq 2) { Write-Host "PawnIO could not be installed, so the RAM is not controlled. Get it from https://pawnio.eu" -ForegroundColor Yellow }
} else {
    Write-Host "`nClosedRGB did not stay running. Log:" -ForegroundColor Red
}
Write-Host "Log: $env:APPDATA\ClosedRGB\background.log"
Write-Host "To change the lighting, run install_startup.bat again. To undo, run remove_startup.bat."
