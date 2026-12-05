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

# Latest successful CI run on main that produced a playable build.
$runs = gh api "repos/$Repo/actions/workflows/ci.yml/runs?branch=main&status=success&event=push&per_page=20" | ConvertFrom-Json
$run = $runs.workflow_runs | Select-Object -First 1
if (-not $run) { Write-Host "No successful main build found yet." -ForegroundColor Yellow; exit 1 }

$stamp = Join-Path $PlayDir "BUILD_COMMIT.txt"
if ((Test-Path $stamp) -and ((Get-Content $stamp -Raw).Trim() -eq $run.head_sha)) {
    Write-Host "Already up to date ($($run.head_sha.Substring(0,7)))."; exit 0
}

$tmp = Join-Path $env:TEMP "uplink-update"
if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
Write-Host "Downloading build $($run.head_sha.Substring(0,7)) ..."
gh run download $run.id --repo $Repo --name uplink-windows-x64 --dir $tmp
if ($LASTEXITCODE -ne 0) { Write-Host "Download failed (the build may have expired, re-run CI on main)." -ForegroundColor Red; exit 1 }

New-Item -ItemType Directory -Force -Path $PlayDir | Out-Null
Copy-Item -Recurse -Force "$tmp\*" $PlayDir
Remove-Item -Recurse -Force $tmp
Write-Host "Updated. Play with: $PlayDir\uplink.exe" -ForegroundColor Green
