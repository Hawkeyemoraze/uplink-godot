# Sim/UI command layer scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\commands.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks cmd.list, game.state, error codes and that the event stream reports
# the session and the balance.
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

$state = Envelope (Bot "cmd game.state")
Check ($null -ne $state -and $state.ok -and $state.result.running) "game.state: an agent is logged in"
$handle = if ($state) { $state.result.handle } else { "" }

$cmds = Bot "cmds"
Check ($cmds -match "(?m)^game\.state\|" -and $cmds -match "(?m)^events\.since\|") "cmds lists the commands"

$unknown = Envelope (Bot "cmd no.such")
Check ($null -ne $unknown -and -not $unknown.ok -and $unknown.error.code -eq "unknown_command") "unknown command has a code"
$badArgs = Envelope (Bot 'cmd events.since {"since":"x"}')
Check ($null -ne $badArgs -and $badArgs.error.code -eq "bad_args") "a mistyped argument is refused"

$events = Bot "events 0"
Check ($events -match '"type":"session\.started"' -and $events -match [regex]::Escape("""handle"":""$handle""")) "events report the session"
Check ($events -match '"type":"agent\.balance"') "events report the balance"

if ($failed) { Write-Host "SCENARIO commands FAILED"; exit 1 } else { Write-Host "SCENARIO commands PASSED"; exit 0 }
