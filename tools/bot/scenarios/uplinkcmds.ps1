# Uplink services commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\uplinkcmds.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the news board and the agent rankings.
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
$failed = $false

$news = Envelope (Bot 'cmd news.list {"max":5}')
Check ($null -ne $news -and $news.ok -and @($news.result.items).Count -le 5) "news.list answers and honours max"
if ($news -and @($news.result.items).Count -gt 0) {
    Check ([string]$news.result.items[0].headline -ne "") "news stories have headlines"
}

$rk = Envelope (Bot 'cmd uplink.rankings {"max":1000}')
Check ($null -ne $rk -and $rk.ok) "uplink.rankings answers"
if ($rk -and $rk.ok) {
    $items = @($rk.result.items)
    $sorted = $true
    for ($i = 1; $i -lt $items.Count; $i++) { if ([int]$items[$i].score -gt [int]$items[$i - 1].score) { $sorted = $false } }
    Check $sorted "rankings are sorted by score"
    $rank = [int]$rk.result.player.rank
    Check ($rank -ge 1 -and $rank -le $items.Count -and $items[$rank - 1].player) "the player is listed at their rank"
}

if ($failed) { Write-Host "SCENARIO uplinkcmds FAILED"; exit 1 } else { Write-Host "SCENARIO uplinkcmds PASSED"; exit 0 }
