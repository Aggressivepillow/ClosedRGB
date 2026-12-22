# ClosedRGB - puts everything a fresh Windows PC needs into one folder. Used by
# the release workflow, and by CI to test installing from it.
param([Parameter(Mandatory)][string]$Out, [string]$Bin = "build\Release")
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot)

New-Item -ItemType Directory -Force -Path "$Out\tools" | Out-Null
foreach ($name in "ClosedRGB_CLI.exe", "ClosedRGB_Background.exe", "ClosedRGB_GUI.exe") {
    $exe = Join-Path $Bin $name
    if (-not (Test-Path $exe)) { throw "missing $exe" }
    # Imported DLL names are plain ASCII in the exe. A fresh PC does not have these.
    $text = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes((Resolve-Path $exe)))
    if ($text -match '(?i)(vcruntime|msvcp)\d+\w*\.dll') { throw "$name needs $($Matches[0]) (Visual C++ runtime)" }
    Copy-Item $exe $Out
}
Get-ChildItem $Bin -Filter *.dll | Copy-Item -Destination $Out
Copy-Item dependencies\PawnIO\SmbusPIIX4.bin, dependencies\PawnIO\AMDFamily17.bin $Out
Copy-Item tools\startup_task.ps1, tools\install_pawnio.ps1 "$Out\tools"
& tools\install_pawnio.ps1 -Download "$Out\tools\PawnIO_setup.exe"
if ($LASTEXITCODE -ne 0) { throw "could not get the PawnIO installer" }
Copy-Item release\install.bat, release\uninstall.bat $Out
Copy-Item LICENSE, NOTICE, README.md, PROTOCOLS.md, .github\RELEASE_NOTES.md $Out
Copy-Item dependencies\README.md "$Out\DEPENDENCIES.md"
