<#
.SYNOPSIS
    Configure, build, test and run CYMATICA on Windows.
.DESCRIPTION
    Works from any PowerShell (including non-interactive agent shells): if the MSVC
    environment is not loaded, it enters the Visual Studio Developer Shell of the
    latest *stable* installation found by vswhere (Preview/Insiders channels are
    ignored because -prerelease is not passed). The environment change only
    affects this script's process.
.PARAMETER Config
    Release (default) or Debug.
.PARAMETER Test
    Run CTest after building.
.PARAMETER Headless
    With -Test, skip tests labelled "device", "perf" or "gpu" (docs/ci.md 1.1).
.PARAMETER Run
    Launch cymatica_game after building.
.PARAMETER SmokeSeconds
    With -Run, close the game automatically after this many seconds.
.PARAMETER Clean
    Delete the build directory of the selected preset first.
.PARAMETER WarningsAsErrors
    Configure with CYMATICA_WARNINGS_AS_ERRORS=ON (/WX). The CI uses it; without it the option is set OFF.
.NOTES
    MSVC toolset: ADR-0001 pins 14.50. Override with $env:CYMATICA_VCVARS_VER
    (set it to an empty string to use the installation default).
    Dependencies: with $env:CYMATICA_DEPS_SRC set to the folder made by scripts/new_worktree.ps1, their sources come
    from there, without network (D-M3-08). Without it CMake downloads them, as always.
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Config = 'Release',
    [switch]$Test,
    [switch]$Headless,
    [switch]$Run,
    [double]$SmokeSeconds = 0,
    [switch]$Clean,
    [switch]$WarningsAsErrors
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

. (Join-Path $PSScriptRoot 'pinned_dependencies.ps1')

function Invoke-Checked([string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "'$Exe $($Arguments -join ' ')' failed with exit code $LASTEXITCODE" }
}

if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found: install Visual Studio Build Tools (see docs/build.md)." }
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsPath) { throw 'No stable Visual Studio installation with the C++ x64 toolset was found.' }

    $toolset = if ($null -ne $env:CYMATICA_VCVARS_VER) { $env:CYMATICA_VCVARS_VER } else { '' }
    $devArgs = '-arch=x64 -host_arch=x64'
    if ($toolset) { $devArgs += " -vcvars_ver=$toolset" }

    Write-Host "[build.ps1] MSVC environment: $vsPath (toolset: $(if ($toolset) { $toolset } else { 'default' }))" -ForegroundColor Cyan
    Import-Module (Join-Path $vsPath 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation -DevCmdArguments $devArgs | Out-Null
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw "MSVC toolset '$toolset' could not be activated." }
}

$preset = "x64-$($Config.ToLower())"
$buildDir = Join-Path $repoRoot "build\$preset"

Push-Location $repoRoot
try {
    if ($Clean -and (Test-Path $buildDir)) {
        Write-Host "[build.ps1] Removing $buildDir" -ForegroundColor Yellow
        Remove-Item -Recurse -Force $buildDir
    }

    $depArgs = @('-U', 'FETCHCONTENT_SOURCE_DIR_*', '-U', 'FETCHCONTENT_FULLY_DISCONNECTED')
    if ($env:CYMATICA_DEPS_SRC) {
        # An overridden source directory skips CMake's own pin, so the commit is checked here.
        $depArgs = @('-DFETCHCONTENT_FULLY_DISCONNECTED=ON')
        foreach ($dep in Get-PinnedDependencies $repoRoot) {
            $src = Join-Path $env:CYMATICA_DEPS_SRC $dep.Name
            if (-not (Test-Path (Join-Path $src '.git'))) { throw "CYMATICA_DEPS_SRC: $src is missing. Run scripts/new_worktree.ps1 -DepsOnly." }
            $head = & git -C $src rev-parse HEAD
            if ($head -ne $dep.Sha) { throw "CYMATICA_DEPS_SRC: $src is at $head, CMakeLists.txt pins $($dep.Sha)." }
            $depArgs += "-DFETCHCONTENT_SOURCE_DIR_$($dep.Name.ToUpper())=$src"
        }
        Write-Host "[build.ps1] Dependencies from $env:CYMATICA_DEPS_SRC" -ForegroundColor Cyan
    }

    $werror = if ($WarningsAsErrors) { 'ON' } else { 'OFF' }
    Invoke-Checked cmake (@('--preset', $preset, "-DCYMATICA_WARNINGS_AS_ERRORS=$werror") + $depArgs)
    # -k 0: keep building after a failed unit, so one run reports every error (with /WX, every warning)
    Invoke-Checked cmake @('--build', '--preset', $preset, '--', '-k', '0')

    if ($Test) {
        $testPreset = if ($Headless) {
            "$preset-headless"
        } else { $preset }
        Invoke-Checked ctest @('--preset', $testPreset)
    }

    if ($Run) {
        $exe = Join-Path $buildDir 'apps\cymatica_game\cymatica_game.exe'
        $runArgs = @()
        if ($SmokeSeconds -gt 0) {
            $runArgs = @('--smoke-seconds', $SmokeSeconds.ToString([Globalization.CultureInfo]::InvariantCulture))
        }
        Invoke-Checked $exe $runArgs
    }
}
finally {
    Pop-Location
}
