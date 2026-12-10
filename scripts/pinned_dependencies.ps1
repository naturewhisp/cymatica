# The FetchContent dependencies with the commits CMakeLists.txt pins. Dot-sourced by build.ps1 and new_worktree.ps1.
function Get-PinnedDependencies([string]$RepoRoot) {
    $text = Get-Content (Join-Path $RepoRoot 'CMakeLists.txt') -Raw
    $found = [regex]::Matches($text, '(?i)\bFetchContent_Declare\s*\(\s*(\w+)\s+GIT_REPOSITORY\s+(\S+)\s+GIT_TAG\s+([0-9a-f]{40})')
    if ($found.Count -ne [regex]::Matches($text, '(?i)\bFetchContent_Declare\s*\(').Count -or $found.Count -eq 0) {
        throw 'CMakeLists.txt: every FetchContent_Declare must pin a 40-digit commit.'
    }
    foreach ($m in $found) {
        [pscustomobject]@{ Name = $m.Groups[1].Value.ToLower(); Url = $m.Groups[2].Value; Sha = $m.Groups[3].Value }
    }
}

# Throws unless $Dir is a git checkout of $Dep at the pinned commit, with no local change.
function Assert-PinnedSource([string]$Dir, $Dep) {
    if (-not (Test-Path (Join-Path $Dir '.git'))) { throw "$Dir is missing. Run scripts/new_worktree.ps1 -DepsOnly." }
    $head = & git -C $Dir rev-parse HEAD
    if ($LASTEXITCODE -ne 0) { throw "$Dir is not a readable git checkout." }
    if ($head -ne $Dep.Sha) { throw "$Dir is at $head, CMakeLists.txt pins $($Dep.Sha): rename that folder and run scripts/new_worktree.ps1 -DepsOnly." }
    $changes = & git -C $Dir status --porcelain --ignored
    if ($LASTEXITCODE -ne 0) { throw "$Dir is not a readable git checkout." }
    if ($changes) { throw "$Dir has local changes: rename that folder and run scripts/new_worktree.ps1 -DepsOnly." }
}
