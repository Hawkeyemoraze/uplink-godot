# World map command scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\mapcmds.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks that map.locations lists the gateway and known links on the map.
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

$map = Envelope (Bot "cmd map.locations")
Check ($null -ne $map -and $map.ok) "map.locations answers"
if ($map -and $map.ok) {
    $r = $map.result
    Check ([int]$r.width -gt 0 -and [int]$r.height -gt 0) "the map has a size"
    Check ([string]$r.gateway.ip -ne "") "the gateway is on the map"
    $locs = @($r.locations)
    Check ($locs.Count -gt 0) "known links are on the map"
    $off = @($locs | Where-Object { [int]$_.x -lt 0 -or [int]$_.x -ge [int]$r.width -or [int]$_.y -lt 0 -or [int]$_.y -ge [int]$r.height }).Count
    Check ($off -eq 0) "every link is inside the map"
}

if ($failed) { Write-Host "SCENARIO mapcmds FAILED"; exit 1 } else { Write-Host "SCENARIO mapcmds PASSED"; exit 0 }
