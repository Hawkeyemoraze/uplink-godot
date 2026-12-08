# Send-mail scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdmail.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the refusals and sends one mail to an unknown address, which the mail
# server bounces (one new mail in the inbox). Jobs answered by mail and joining ARC run in the smoke mode cmdmail.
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

Check ((Code (Envelope (Bot 'cmd message.send {"body":"hi"}'))) -eq "no_recipient") "message.send with no recipient is no_recipient"
Check ((Code (Envelope (Bot 'cmd message.send {"to":"PLAYER","attach":"No_Such_File"}'))) -eq "not_owned") "attaching a missing file is not_owned"
Check ((Code (Envelope (Bot 'cmd message.send {"reply":999999}'))) -eq "no_message") "replying to a missing mail is no_message"
$b = Envelope (Bot 'cmd message.send {"to":"nobody@nowhere.net","subject":"scenario","body":"anyone?"}')
Check ($null -ne $b -and $b.ok -and -not $b.result.delivered -and $b.result.replies.Count -ge 1) "a mail to an unknown address bounces"

if ($failed) { Write-Host "SCENARIO cmdmail FAILED"; exit 1 } else { Write-Host "SCENARIO cmdmail PASSED"; exit 0 }
