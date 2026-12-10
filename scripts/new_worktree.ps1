<#
.SYNOPSIS
    Make the folder and branch of one parallel track (D-M3-08, AGENTS 6.3).
.DESCRIPTION
    Adds a git worktree <repository>-wt\<milestone>-<track> on a new branch <milestone>/<track> that starts from main,
    and one shared copy of the pinned dependency sources in <repository>-wt\deps. Removes nothing.
.EXAMPLE
    .\scripts\new_worktree.ps1 -Track visual
.PARAMETER DepsOnly
    Only make or check the copy of the dependencies.
#>
[CmdletBinding()]
param(
    [ValidatePattern('^[a-z][a-z0-9]*$', Options = 'None')][string]$Track,
    [ValidatePattern('^m[0-9]+$', Options = 'None')][string]$Milestone = 'm3',
    [switch]$DepsOnly
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'pinned_dependencies.ps1')
if (-not $Track -and -not $DepsOnly) { throw 'Give -Track <name> or -DepsOnly.' }

function Invoke-Git([string[]]$Arguments) {
    & git @Arguments
    if ($LASTEXITCODE -ne 0) { throw "git $($Arguments -join ' ') failed with exit code $LASTEXITCODE" }
}

# The main checkout, also when this runs from a worktree.
$common = Invoke-Git @('-C', $PSScriptRoot, 'rev-parse', '--path-format=absolute', '--git-common-dir')
$main = (Resolve-Path (Split-Path $common -Parent)).Path
$base = "$main-wt"
$deps = Join-Path $base 'deps'

foreach ($dep in Get-PinnedDependencies $main) {
    $dir = Join-Path $deps $dep.Name
    if (Test-Path $dir) {
        Assert-PinnedSource $dir $dep
        continue
    }
    # The sources the main checkout already downloaded, else the official repository.
    $local = Join-Path $main "build\x64-release\_deps\$($dep.Name)-src"
    $from = $dep.Url
    if (Test-Path (Join-Path $local '.git')) {
        $ErrorActionPreference = 'Continue'  # Windows PowerShell 5.1 stops on any redirected stderr
        & git -C $local cat-file -e "$($dep.Sha)^{commit}" 2>$null
        $ErrorActionPreference = 'Stop'
        if ($LASTEXITCODE -eq 0) { $from = $local }
    }
    Write-Host "[new_worktree] $($dep.Name) from $from" -ForegroundColor Cyan
    $partial = "$dir.partial-$PID"
    Invoke-Git @('clone', '--quiet', '--no-checkout', $from, $partial)
    Invoke-Git @('-C', $partial, '-c', 'advice.detachedHead=false', 'checkout', '--quiet', $dep.Sha)
    Rename-Item $partial $dir
}

if (-not $DepsOnly) {
    $path = Join-Path $base "$Milestone-$Track"
    $branch = "$Milestone/$Track"
    if (Test-Path $path) { throw "$path already exists." }
    & git -C $main show-ref --verify --quiet "refs/heads/$branch"
    if ($LASTEXITCODE -eq 0) { throw "Branch $branch already exists." }
    $open = @(Invoke-Git @('-C', $main, 'worktree', 'list', '--porcelain') | Where-Object { $_ -like "branch refs/heads/$Milestone/*" })
    if ($open.Count -ge 3) { throw "Three tracks of $Milestone are already open (D-M3-08)." }
    try { Invoke-Git @('-C', $main, 'worktree', 'add', '--quiet', '-b', $branch, $path, 'main') }
    catch { throw "$_. Nothing is removed: look at $path and at branch $branch before running again." }
    Write-Host "[new_worktree] $path on $branch" -ForegroundColor Green
}
Write-Host "Before building in a worktree:"
Write-Host "  `$env:CYMATICA_DEPS_SRC = '$deps'"
