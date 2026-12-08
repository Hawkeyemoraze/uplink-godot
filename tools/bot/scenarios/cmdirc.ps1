# IRC screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdirc.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Reads the IRC screen and checks the refusals without connecting anywhere (the chat runs against a loopback server in the smoke mode cmdirc).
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

$st = Envelope (Bot "cmd irc.state")
Check ($null -ne $st -and $st.ok) "irc.state answers"
Check ((Code (Envelope (Bot "cmd irc.send"))) -eq "bad_args") "irc.send without text is bad_args"
if ($st -and $st.ok -and -not $st.result.connected) {
    Check ((Code (Envelope (Bot 'cmd irc.send {"text":"hello"}'))) -eq "not_connected") "irc.send while offline is not_connected"
    Check ((Code (Envelope (Bot "cmd irc.disconnect"))) -eq "not_connected") "irc.disconnect while offline is not_connected"
    if (-not $st.result.installed) {
        Check ((Code (Envelope (Bot "cmd irc.connect"))) -eq "not_installed") "irc.connect without the upgrade is not_installed"
    }
}

if ($failed) { Write-Host "SCENARIO cmdirc FAILED"; exit 1 } else { Write-Host "SCENARIO cmdirc PASSED"; exit 0 }
