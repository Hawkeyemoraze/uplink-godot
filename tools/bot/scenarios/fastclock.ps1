# Fast clock scenario for a running game under bot control (smoke mode "fastclock", world/date.cpp).
#   tools\bot\scenarios\fastclock.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Goes to megafast for a few seconds and checks the game clock only moves
# forward (it used to jump back to an overdue event and stick), then restores normal speed.
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
function Envelope([string]$text) {
    $line = ($text -split "`n" | Where-Object { $_.Trim().StartsWith("{") } | Select-Object -First 1)
    if (-not $line) { return $null }
    return ($line | ConvertFrom-Json)
}
# "hh:mm.ss, d Month yyyy" -> sortable number
function Stamp([string]$date) {
    if ($date -notmatch '^(\d+):(\d+)\.(\d+), (\d+) (\w+) (\d+)$') { return -1 }
    $months = @("January","February","March","April","May","June","July","August","September","October","November","December")
    $m = [array]::IndexOf($months, $Matches[5])
    return ((([int64]$Matches[6] * 12 + $m) * 31 + [int64]$Matches[4]) * 24 + [int64]$Matches[1]) * 3600 + [int64]$Matches[2] * 60 + [int64]$Matches[3]
}
$failed = $false

$before = Envelope (Bot 'cmd game.state')
Check ($null -ne $before -and $before.ok -and $before.result.running) "an agent is playing"
if ($before -and $before.ok) {
    $t0 = Stamp ([string]$before.result.date)
    $null = Bot 'cmd game.speed {"speed":3}'
    $last = $t0
    $backwards = $false
    for ($i = 0; $i -lt 6; $i++) {
        Start-Sleep -Milliseconds 500
        $st = Envelope (Bot 'cmd game.state')
        $t = Stamp ([string]$st.result.date)
        if ($t -lt $last) { $backwards = $true }
        $last = $t
    }
    $null = Bot 'cmd game.speed {"speed":1}'
    Check (-not $backwards) "the clock never went back at megafast"
    Check ($last -gt $t0) "the clock moved forward at megafast"
}
if ($failed) { exit 1 }
