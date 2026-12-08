# Connection Analyser scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdanalyser.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Reads the Connection Analyser and checks the refusals; changes nothing (the bypass runs in the smoke mode cmdanalyser).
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

$st = Envelope (Bot "cmd analyser.state")
Check ($null -ne $st -and $st.ok) "analyser.state answers"
Check ((Code (Envelope (Bot "cmd analyser.bypass"))) -eq "bad_args") "analyser.bypass without an index is bad_args"
if ($st -and $st.ok) {
    if (-not $st.result.installed) {
        Check ((Code (Envelope (Bot 'cmd analyser.bypass {"index":0}'))) -eq "not_installed") "analyser.bypass without the upgrade is not_installed"
    } elseif (-not $st.result.connected) {
        Check ((Code (Envelope (Bot 'cmd analyser.bypass {"index":0}'))) -eq "not_connected") "analyser.bypass while not connected is not_connected"
    } else {
        Check ((Code (Envelope (Bot 'cmd analyser.bypass {"index":99}'))) -eq "no_system") "analyser.bypass of system 99 is no_system"
    }
}

if ($failed) { Write-Host "SCENARIO cmdanalyser FAILED"; exit 1 } else { Write-Host "SCENARIO cmdanalyser PASSED"; exit 0 }
