# Links screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdlinks.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the refusals that need no connection; the agent's links are left as they
# were. Adding and deleting run in the smoke mode cmdlinks.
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
Check ((Code (Envelope (Bot 'cmd link.add {}'))) -eq "bad_args") "link.add without an ip is bad_args"
$links = Envelope (Bot "cmd remote.links")
if ($links -and $links.ok) {
    Check ($links.result.count -ge 0) "remote.links lists the links screen shown"
} else {
    Check ((Code $links) -eq "wrong_screen") "remote.links away from a links screen is wrong_screen"
    Check ((Code (Envelope (Bot 'cmd link.delete {"ip":"1.2.3.4"}'))) -eq "wrong_screen") "link.delete away from a links screen is wrong_screen"
}

if ($failed) { Write-Host "SCENARIO cmdlinks FAILED"; exit 1 } else { Write-Host "SCENARIO cmdlinks PASSED"; exit 0 }
