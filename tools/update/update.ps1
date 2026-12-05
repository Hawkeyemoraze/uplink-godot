# ReImagined: download the latest successful main build from GitHub Actions into a play folder.
# Saves live in %APPDATA% and are never touched. Needs GitHub CLI (gh), signed in once: gh auth login
param(
    [string] $PlayDir = "C:\Documents\Uplink Project\play",
    [string] $Repo    = "hawkeyemoraze/uplink-reimagined"
)
$ErrorActionPreference = "Stop"
if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
    Write-Host "GitHub CLI not found. Install it once with:  winget install GitHub.cli" -ForegroundColor Yellow
    exit 1
}
gh auth status *> $null
if ($LASTEXITCODE -ne 0) { Write-Host "Run  gh auth login  once, then try again." -ForegroundColor Yellow; exit 1 }

# Newest non-expired playable build produced from main (only builds that finished packaging exist here).
$arts = gh api "repos/$Repo/actions/artifacts?name=uplink-windows-x64&per_page=30" | ConvertFrom-Json
$art = $arts.artifacts | Where-Object { -not $_.expired -and $_.workflow_run.head_branch -eq "main" } | Select-Object -First 1
if (-not $art) {
    Write-Host "No playable build is available yet. The first one is still being built (about 10 minutes after a change lands on main). Try again shortly." -ForegroundColor Yellow
    exit 1
}
$sha = $art.workflow_run.head_sha
$runId = $art.workflow_run.id

$stamp = Join-Path $PlayDir "BUILD_COMMIT.txt"
if ((Test-Path $stamp) -and ((Get-Content $stamp -Raw).Trim() -eq $sha)) {
    Write-Host "Already up to date ($($sha.Substring(0,7)))."; exit 0
}

$tmp = Join-Path $env:TEMP "uplink-update"
if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
Write-Host "Downloading build $($sha.Substring(0,7)) ..."
gh run download $runId --repo $Repo --name uplink-windows-x64 --dir $tmp
if ($LASTEXITCODE -ne 0) { Write-Host "Download failed (the build may have expired, re-run CI on main)." -ForegroundColor Red; exit 1 }

New-Item -ItemType Directory -Force -Path $PlayDir | Out-Null
Copy-Item -Recurse -Force "$tmp\*" $PlayDir
Remove-Item -Recurse -Force $tmp
Write-Host "Updated. Play with: $PlayDir\uplink.exe" -ForegroundColor Green
