# Info, market and board screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdinfo.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the screen command refusals without connecting anywhere (the timed session
# that follows keeps the agent as it was). Trades, links and the employer conference run in the smoke mode cmdinfo.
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
Check ((Code (Envelope (Bot 'cmd share.trade {}'))) -eq "bad_args") "share.trade without an action is bad_args"
Check ((Code (Envelope (Bot 'cmd contact.ask {}'))) -eq "bad_args") "contact.ask without an index is bad_args"
if ($state -and $state.ok -and -not $state.result.connected) {
    foreach ($c in @("companyinfo.view", "contact.view", "bbs.view", "shares.list", "share.view")) {
        Check ((Code (Envelope (Bot "cmd $c"))) -eq "not_connected") "$c while not connected is not_connected"
    }
}

if ($failed) { Write-Host "SCENARIO cmdinfo FAILED"; exit 1 } else { Write-Host "SCENARIO cmdinfo PASSED"; exit 0 }
