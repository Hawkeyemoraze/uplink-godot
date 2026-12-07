# Session commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdsession.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks session.list and the refusals while playing, without logging out (the timed
# session that follows keeps the agent). The full end / new / load cycle runs in the smoke mode cmdsession.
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

$list = Envelope (Bot "cmd session.list")
Check ($null -ne $list -and $list.ok -and $list.result.running -and $list.result.handle) "session.list: an agent is logged in"
Check ($null -ne $list -and @($list.result.cities).Count -gt 0 -and @($list.result.difficulties).Count -gt 0) "session.list offers cities and difficulties"
$handle = if ($list) { [string]$list.result.handle } else { "" }
Check ((Code (Envelope (Bot 'cmd session.new {"handle":"RiScenarioB","password":"pw"}'))) -eq "session_running") "session.new while playing is session_running"
Check ((Code (Envelope (Bot ('cmd session.load {"handle":"' + $handle + '"}')))) -eq "session_running") "session.load while playing is session_running"
Check ((Code (Envelope (Bot 'cmd session.new {"handle":"x"}'))) -eq "bad_args") "session.new without a password is bad_args"
$state = Envelope (Bot "cmd game.state")
Check ($null -ne $state -and $state.ok -and $state.result.handle -eq $handle) "still the same agent"

if ($failed) { Write-Host "SCENARIO cmdsession FAILED"; exit 1 } else { Write-Host "SCENARIO cmdsession PASSED"; exit 0 }
