# Status screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdstatus.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Reads the local Status screen through agent.status; changes nothing.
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

$st = Envelope (Bot "cmd agent.status")
Check ($null -ne $st -and $st.ok) "agent.status answers"
if ($st -and $st.ok) {
    Check ([int]$st.result.uplink.grade -ge 1) "agent.status has an Uplink grade"
    Check (-not [string]::IsNullOrEmpty([string]$st.result.uplink.name)) "agent.status has an Uplink rating name"
    Check (-not [string]::IsNullOrEmpty([string]$st.result.criminal.convictions)) "agent.status has a criminal record line"
    Check ($null -ne $st.result.awards) "agent.status lists awards"
}
Check ((Code (Envelope (Bot 'cmd agent.status {"x":1}'))) -eq "bad_args") "agent.status with an unknown argument is bad_args"

if ($failed) { Write-Host "SCENARIO cmdstatus FAILED"; exit 1 } else { Write-Host "SCENARIO cmdstatus PASSED"; exit 0 }
