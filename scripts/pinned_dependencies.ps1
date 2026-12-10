# The FetchContent dependencies with the commits CMakeLists.txt pins. Dot-sourced by build.ps1 and new_worktree.ps1.
function Get-PinnedDependencies([string]$RepoRoot) {
    $text = Get-Content (Join-Path $RepoRoot 'CMakeLists.txt') -Raw
    $found = [regex]::Matches($text, 'FetchContent_Declare\((\w+)\s+GIT_REPOSITORY\s+(\S+)\s+GIT_TAG\s+([0-9a-f]{40})')
    if ($found.Count -ne [regex]::Matches($text, 'FetchContent_Declare\(').Count -or $found.Count -eq 0) {
        throw 'CMakeLists.txt: every FetchContent_Declare must pin a 40-digit commit.'
    }
    foreach ($m in $found) {
        [pscustomobject]@{ Name = $m.Groups[1].Value.ToLower(); Url = $m.Groups[2].Value; Sha = $m.Groups[3].Value }
    }
}
