# ClosedRGB - installs PawnIO, the signed driver behind the RAM lighting and the
# CPU temperature, on PCs that do not have it yet. Run by startup_task.ps1 as
# Administrator; not meant to be run by hand.
#
# A release zip carries PawnIO's own installer, unmodified, next to this script,
# so no internet is needed. Without it (a source checkout) the same file is
# downloaded. Either way it only runs if its SHA-256 matches the one below.
# An installed PawnIO, whatever its version, is left alone.
#   (no arguments)     install PawnIO if it is missing
#   -Download <file>   only fetch and check the installer (used to build a release)
# Exit codes: 0 = PawnIO is installed, 3010 = installed, restart Windows, 1 = failed

param([string]$Download)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"  # the progress bar makes 5.1 downloads crawl

# To update: change all three together, and the version in dependencies/README.md.
$version = "2.2.0"
$url = "https://github.com/namazso/PawnIO.Setup/releases/download/$version/PawnIO_setup.exe"
$sha256 = "1F519A22E47187F70A1379A48CA604981C4FCF694F4E65B734AAA74A9FBA3032"

function Get-Installer([string]$file) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -Uri $url -OutFile $file -UseBasicParsing
}

function Assert-Installer([string]$file) {
    $actual = (Get-FileHash $file -Algorithm SHA256).Hash
    if ($actual -ne $sha256) { throw "$file is not the expected PawnIO $version installer (SHA-256 $actual)." }
}

$private = $null
try {
    if ($Download) {
        Get-Installer $Download
        Assert-Installer $Download
        exit 0
    }

    # The same file ClosedRGB loads.
    $library = Join-Path $env:ProgramFiles "PawnIO\PawnIOLib.dll"
    if (Test-Path $library) {
        Write-Host "PawnIO is already installed."
        exit 0
    }

    # Check and run a copy that only Administrators can change, so the file
    # cannot be swapped between the check and the start.
    $dir = Join-Path $env:ProgramFiles "ClosedRGB"
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $private = Join-Path $dir "PawnIO_setup.exe"
    $bundled = Join-Path $PSScriptRoot "PawnIO_setup.exe"
    if (Test-Path $bundled) {
        Copy-Item $bundled $private -Force
    } else {
        Write-Host "Downloading PawnIO $version..."
        Get-Installer $private
    }
    Assert-Installer $private
    Unblock-File $private  # no "downloaded from the internet" prompt

    Write-Host "Installing PawnIO $version..."
    $code = (Start-Process -FilePath $private -ArgumentList "-install", "-silent" -Wait -PassThru).ExitCode
    if ($code -ne 0 -and $code -ne 3010) { throw "the PawnIO installer failed with code $code." }
    if (-not (Test-Path $library)) { throw "the PawnIO installer finished, but $library is missing." }
    exit $code
} catch {
    Write-Host "PawnIO: $_" -ForegroundColor Red
    exit 1
} finally {
    if ($private) { Remove-Item $private -Force -ErrorAction SilentlyContinue }
}
