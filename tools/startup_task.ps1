# ClosedRGB - the Administrator part of install_startup.ps1. Run by it with one
# UAC prompt; not meant to be run by hand.
#
# Installs ClosedRGB_Background.exe, the PawnIO modules and ClosedRGB_GUI.exe
# (opened, without Administrator rights, from the tray icon) to
# %ProgramFiles%\ClosedRGB (only Administrators can change files there, which
# matters because the program runs with Administrator rights) and registers a
# "ClosedRGB" scheduled task that starts it at your login with highest
# privileges. Administrator rights are what PawnIO needs to reach the RAM.
# PawnIO itself is installed first if the PC does not have it (install_pawnio.ps1).
#   -Source <dir> -User <DOMAIN\name>   install / update and start it now
#   -Remove                             stop it, remove the task and the files (PawnIO stays:
#                                       other programs may use it)
#   -Pause / -Resume                    stop it / start it again (run_selftest.ps1)
# Exit codes: 0 = done, 3010 = done, restart Windows for PawnIO,
#             2 = ClosedRGB installed but PawnIO was not (no RAM lighting), 1 = failed

param([string]$Source, [string]$User, [switch]$Remove, [switch]$Pause, [switch]$Resume)
$ErrorActionPreference = "Stop"

$taskName = "ClosedRGB"
$exeName = "ClosedRGB_Background.exe"
$installDir = Join-Path $env:ProgramFiles "ClosedRGB"

function Stop-Background {
    Stop-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
    Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 800
}

try {
    if ($Resume) {
        Start-ScheduledTask -TaskName $taskName
        exit 0
    }
    Stop-Background
    if ($Pause) {
        if (Get-Process -Name "ClosedRGB_Background" -ErrorAction SilentlyContinue) { throw "ClosedRGB is still running." }
        exit 0
    }
    if ($Remove) {
        Unregister-ScheduledTask -TaskName $taskName -Confirm:$false -ErrorAction SilentlyContinue
        if (Test-Path $installDir) { Remove-Item $installDir -Recurse -Force }
        exit 0
    }
    if (-not $Source -or -not $User) { throw "Source and User are required." }

    New-Item -ItemType Directory -Force -Path $installDir | Out-Null
    Copy-Item (Join-Path $Source $exeName) $installDir -Force
    Copy-Item (Join-Path $Source "SmbusPIIX4.bin") $installDir -Force
    $amd = Join-Path $Source "AMDFamily17.bin"
    if (Test-Path $amd) { Copy-Item $amd $installDir -Force }
    $gui = Join-Path $Source "ClosedRGB_GUI.exe"
    if (Test-Path $gui) {
        # An open window would lock the old file. It only previews and edits settings.
        Get-Process -Name "ClosedRGB_GUI" -ErrorAction SilentlyContinue |
            Where-Object { $_.Path -and (Split-Path $_.Path) -eq $installDir } | Stop-Process -Force
        Start-Sleep -Milliseconds 300
        Copy-Item $gui $installDir -Force
    } elseif (Test-Path (Join-Path $Source "headless")) {
        # Dreamview's copy comes without the window: take an earlier one away, and the tray icon with it.
        $old = Join-Path $installDir "ClosedRGB_GUI.exe"
        Get-Process -Name "ClosedRGB_GUI" -ErrorAction SilentlyContinue |
            Where-Object { $_.Path -and (Split-Path $_.Path) -eq $installDir } | Stop-Process -Force
        Start-Sleep -Milliseconds 300
        if (Test-Path $old) { Remove-Item $old -Force }
    }

    # Before the start below, so the RAM works right away.
    & (Join-Path $PSScriptRoot "install_pawnio.ps1")
    $pawnio = $LASTEXITCODE

    $exe = Join-Path $installDir $exeName
    $action = New-ScheduledTaskAction -Execute $exe -WorkingDirectory $installDir
    $trigger = New-ScheduledTaskTrigger -AtLogOn -User $User
    $principal = New-ScheduledTaskPrincipal -UserId $User -LogonType Interactive -RunLevel Highest
    # No time limit (the default would stop it after 3 days), and keep running on battery.
    $settings = New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -AllowStartIfOnBatteries `
        -DontStopIfGoingOnBatteries -MultipleInstances IgnoreNew
    Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Principal $principal `
        -Settings $settings -Description "ClosedRGB: restore lighting (incl. RAM) at login" -Force | Out-Null
    Start-ScheduledTask -TaskName $taskName
    if ($pawnio -eq 3010) { exit 3010 }
    if ($pawnio -ne 0) {
        Start-Sleep -Seconds 8  # keep the reason above readable
        exit 2
    }
    exit 0
} catch {
    Write-Host "ERROR: $_" -ForegroundColor Red
    Start-Sleep -Seconds 8
    exit 1
}
