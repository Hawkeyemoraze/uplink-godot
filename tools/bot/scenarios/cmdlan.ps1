# LAN view scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdlan.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the LAN command refusals without connecting anywhere (the timed session
# that follows keeps the agent as it was). Probing, selecting and moving through a LAN run in the smoke mode cmdlan.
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

$state = Envelope (Bot "cmd connection.state")
Check ($null -ne $state -and $state.ok) "connection.state answers"
Check ((Code (Envelope (Bot 'cmd lan.select {}'))) -eq "bad_args") "lan.select without a system is bad_args"
Check ((Code (Envelope (Bot 'cmd lan.tool {"title":"File_Copier"}'))) -eq "wrong_tool") "lan.tool with a tool that is not a LAN tool is wrong_tool"
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot "cmd lan.state"))) -eq "not_connected") "lan.state while not connected is not_connected"
    Check ((Code (Envelope (Bot 'cmd lan.connect {"system":0}'))) -eq "not_connected") "lan.connect while not connected is not_connected"
}

if ($failed) { Write-Host "SCENARIO cmdlan FAILED"; exit 1 } else { Write-Host "SCENARIO cmdlan PASSED"; exit 0 }
