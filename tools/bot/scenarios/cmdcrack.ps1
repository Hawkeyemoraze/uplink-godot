# Password cracker scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdcrack.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the tool.run login refusals without connecting anywhere (the timed session
# that follows keeps the agent as it was). The full crack and login runs in the smoke mode cmdcrack.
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
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"Password_Breaker","login":true,"file":0}'))) -eq "bad_args") "login together with file is bad_args"
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot 'cmd tool.run {"title":"Password_Breaker","login":true}'))) -eq "not_connected") "a crack while not connected is not_connected"
}
$tools = Envelope (Bot "cmd tools.list")
Check ($null -ne $tools -and $tools.ok) "tools.list answers"

if ($failed) { Write-Host "SCENARIO cmdcrack FAILED"; exit 1 } else { Write-Host "SCENARIO cmdcrack PASSED"; exit 0 }
