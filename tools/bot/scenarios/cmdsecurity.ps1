# Security and gateway screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdsecurity.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Reads where the gateway is and checks the security / gateway command refusals without
# connecting anywhere or buying anything (the timed session that follows keeps the agent as it was). The toggles,
# the exchange and the gateway map run in the smoke mode cmdsecurity.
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
function Code($envelope) {
    if ($null -eq $envelope -or $envelope.ok) { return "" }
    return [string]$envelope.error.code
}
$failed = $false

$state = Envelope (Bot "cmd connection.state")
Check ($null -ne $state -and $state.ok) "connection.state answers"
$loc = Envelope (Bot "cmd gateway.location")
Check ($null -ne $loc -and $loc.ok -and [string]$loc.result.nearest -ne "") "gateway.location names the nearest city"
Check ((Code (Envelope (Bot 'cmd security.toggle {}'))) -eq "bad_args") "security.toggle without an index is bad_args"
Check ((Code (Envelope (Bot 'cmd changegateway.confirm {}'))) -eq "bad_args") "changegateway.confirm without proceed is bad_args"
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot "cmd security.view"))) -eq "not_connected") "security.view while not connected is not_connected"
    Check ((Code (Envelope (Bot "cmd changegateway.list"))) -eq "not_connected") "changegateway.list while not connected is not_connected"
    Check ((Code (Envelope (Bot "cmd nearestgateway.list"))) -eq "not_connected") "nearestgateway.list while not connected is not_connected"
}

if ($failed) { Write-Host "SCENARIO cmdsecurity FAILED"; exit 1 } else { Write-Host "SCENARIO cmdsecurity PASSED"; exit 0 }
