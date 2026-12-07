# Mission board scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdbbs.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Lists the BBS and checks the refusals; it does not accept a contract (the timed
# session that follows keeps the agent as it was). Accepting runs in the smoke mode cmdbbs.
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

$list = Envelope (Bot "cmd missions.available")
Check ($null -ne $list -and $list.ok) "missions.available answers"
$items = if ($list -and $list.ok) { @($list.result.items) } else { @() }
Check ($items.Count -gt 0) "the BBS has contracts ($($items.Count))"
$bad = @($items | Where-Object { -not $_.employer -or $_.pay -lt 0 -or ($_.readable -and -not $_.description) -or (-not $_.can_accept -and -not $_.why) })
Check ($bad.Count -eq 0) "every contract has employer, pay, description when readable and a reason when it cannot be accepted"
Check ((Code (Envelope (Bot 'cmd missions.available {"hub":"nope"}'))) -eq "bad_args") "an unknown hub is bad_args"
Check ((Code (Envelope (Bot 'cmd mission.accept {"index":100000}'))) -eq "no_mission") "a bad index is no_mission"
$refused = @($items | Where-Object { -not $_.can_accept } | Select-Object -First 1)
if ($refused.Count -gt 0) {
    $code = Code (Envelope (Bot ('cmd mission.accept {"index":' + $refused[0].index + '}')))
    Check ($code -eq $refused[0].why) "accepting a refused contract gives its reason ($code)"
}

if ($failed) { Write-Host "SCENARIO cmdbbs FAILED"; exit 1 } else { Write-Host "SCENARIO cmdbbs PASSED"; exit 0 }
