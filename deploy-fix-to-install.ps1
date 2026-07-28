<#
.SYNOPSIS
    Copy the freshly-built ConEmu core binaries over an existing ConEmu
    install so the fix can be tested there, with backup/restore.

.DESCRIPTION
    ConEmu version-locks its core binaries (ConEmu64.exe, ConEmuC*, ConEmuCD*,
    ConEmuHk*, ExtendedConsole*) and refuses to run a mismatched mix, so this
    replaces the whole set as one unit rather than a single DLL. Only files
    that already exist in the install are touched, so a 64-bit-only install is
    not given stray 32-bit-GUI binaries.

    Originals are backed up once into <install>\_fix_backup so -Restore can
    return the install to its shipped state.

.PARAMETER Restore
    Restore the install from the backup taken on the first -Install run.

.PARAMETER IncludeConnector
    Also copy the locally-built conemu-cyg-64.exe. The connector calls into
    ConEmuHk, so a fresh ConEmuHk may need the matching connector.

.PARAMETER InstallDir
    Target install. Defaults to "$env:ProgramFiles\ConEmu".
#>
[CmdletBinding()]
param(
    [switch]$Restore,
    [switch]$IncludeConnector,
    [string]$InstallDir = "$env:ProgramFiles\ConEmu"
)

$ErrorActionPreference = 'Stop'
$DevDir = Join-Path $PSScriptRoot 'Release'
$BackupDir = Join-Path $InstallDir '_fix_backup'

# Writing into Program Files and replacing in-use binaries needs elevation;
# relaunch elevated with the same switches if we are not already admin.
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
        ).IsInRole([Security.Principal.WindowsBuiltinRole]::Administrator)
if (-not $admin) {
    $argline = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    if ($Restore) { $argline += ' -Restore' }
    if ($IncludeConnector) { $argline += ' -IncludeConnector' }
    $argline += " -InstallDir `"$InstallDir`""
    Start-Process powershell -Verb RunAs -ArgumentList $argline
    return
}

# Core binaries are interdependent and version-checked: replace as a set.
# Paths are relative to the install root (helpers live in the ConEmu\ subdir).
$files = @(
    'ConEmu64.exe',
    'ConEmu\ConEmuC.exe',  'ConEmu\ConEmuC64.exe',
    'ConEmu\ConEmuCD.dll', 'ConEmu\ConEmuCD64.dll',
    'ConEmu\ConEmuHk.dll', 'ConEmu\ConEmuHk64.dll',
    'ConEmu\ExtendedConsole.dll', 'ConEmu\ExtendedConsole64.dll'
)
if ($IncludeConnector) { $files += 'ConEmu\conemu-cyg-64.exe' }

if (-not (Test-Path $InstallDir)) { throw "Install not found: $InstallDir" }

# A locked binary means it is loaded; copying over it would fail mid-set and
# leave a version-mismatched install, so refuse up front.
$running = Get-Process -Name ConEmu64, ConEmu, ConEmuC, ConEmuC64 -ErrorAction SilentlyContinue
if ($running) {
    throw "ConEmu is running (PID $($running.Id -join ', ')). Close all ConEmu windows first."
}

if ($Restore) {
    if (-not (Test-Path $BackupDir)) { throw "No backup at $BackupDir" }
    foreach ($rel in $files) {
        $bak = Join-Path $BackupDir $rel
        if (Test-Path $bak) {
            Copy-Item $bak (Join-Path $InstallDir $rel) -Force
            Write-Host "restored $rel"
        }
    }
    Write-Host "Done. Backup left in place at $BackupDir."
    return
}

foreach ($rel in $files) {
    $src = Join-Path $DevDir $rel
    $dst = Join-Path $InstallDir $rel
    if (-not (Test-Path $src)) { throw "Built file missing: $src (build x64+Win32 Release first)" }
    # Only patch files the install actually ships, so we never add binaries
    # (e.g. a 32-bit GUI) that this install was not set up with.
    if (-not (Test-Path $dst)) { Write-Host "skip $rel (not in install)"; continue }

    # Back up the shipped original once; never overwrite an existing backup so
    # -Restore always returns to the pristine state, not a prior patch.
    $bak = Join-Path $BackupDir $rel
    if (-not (Test-Path $bak)) {
        New-Item -ItemType Directory -Force (Split-Path $bak) | Out-Null
        Copy-Item $dst $bak
    }
    Copy-Item $src $dst -Force
    Write-Host "patched $rel"
}
Write-Host ""
Write-Host "Done. Original binaries backed up under $BackupDir."
Write-Host "Revert with:  .\deploy-fix-to-install.ps1 -Restore"
