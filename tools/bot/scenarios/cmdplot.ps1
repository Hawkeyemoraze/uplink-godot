# Plot screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdplot.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the plot screen command refusals without connecting anywhere (the timed session
# that follows keeps the agent as it was). The screens themselves are driven in the smoke mode cmdplot.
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
$list = Envelope (Bot 'cmd cmd.list {"prefix":"plot."}')
Check ($null -ne $list -and $list.ok) "cmd.list answers for plot."
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot "cmd plot.view"))) -eq "not_connected") "plot.view while not connected is not_connected"
    Check ((Code (Envelope (Bot "cmd plot.close"))) -eq "not_connected") "plot.close while not connected is not_connected"
    Check ((Code (Envelope (Bot 'cmd radio.tune {"step":"up"}'))) -eq "not_connected") "radio.tune while not connected is not_connected"
    Check ((Code (Envelope (Bot 'cmd nuclearwar.attack {"index":0}'))) -eq "not_connected") "nuclearwar.attack while not connected is not_connected"
}

if ($failed) { Write-Host "SCENARIO cmdplot FAILED"; exit 1 } else { Write-Host "SCENARIO cmdplot PASSED"; exit 0 }
