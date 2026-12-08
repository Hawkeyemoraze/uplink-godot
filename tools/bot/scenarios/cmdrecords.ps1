# Record database scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdrecords.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the record command refusals without connecting anywhere (the timed session
# that follows keeps the agent as it was). The searches and edits run in the smoke mode cmdrecords.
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
Check ((Code (Envelope (Bot 'cmd record.search {}'))) -eq "bad_args") "record.search without a name is bad_args"
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot "cmd record.view"))) -eq "not_connected") "record.view while not connected is not_connected"
    Check ((Code (Envelope (Bot 'cmd record.set {"fields":{"College":"x"}}'))) -eq "not_connected") "record.set while not connected is not_connected"
}

if ($failed) { Write-Host "SCENARIO cmdrecords FAILED"; exit 1 } else { Write-Host "SCENARIO cmdrecords PASSED"; exit 0 }
