# High-security gate scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdhighsec.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the refusals that need no connection; nothing is changed. Passing a gate
# (login, cypher, voice print, Security v2 puzzles) runs in the smoke mode cmdhighsec.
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
Check ((Code (Envelope (Bot 'cmd tool.play {"pid":999999}'))) -eq "no_task") "tool.play of no task is no_task"
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Copier","screen":true}'))) -eq "wrong_tool") "File_Copier with screen:true is wrong_tool"
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot "cmd highsec.systems"))) -eq "not_connected") "highsec.systems while not connected is not_connected"
    Check ((Code (Envelope (Bot "cmd cypher.view"))) -eq "not_connected") "cypher.view while not connected is not_connected"
    Check ((Code (Envelope (Bot "cmd puzzle.view"))) -eq "not_connected") "puzzle.view while not connected is not_connected"
}

if ($failed) { Write-Host "SCENARIO cmdhighsec FAILED"; exit 1 } else { Write-Host "SCENARIO cmdhighsec PASSED"; exit 0 }
