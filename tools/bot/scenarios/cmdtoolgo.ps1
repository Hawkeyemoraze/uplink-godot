# Tool Go button scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdtoolgo.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the refusals that change nothing. Running the lookups, Defrag and the
# disablers, and Log_Modifier's editor, runs in the smoke modes cmdtoolgo and cmdtools.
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

Check ((Code (Envelope (Bot 'cmd tool.go {}'))) -eq "bad_args") "tool.go with nothing is bad_args"
Check ((Code (Envelope (Bot 'cmd tool.go {"pid":999999}'))) -eq "no_task") "tool.go on no task is no_task"
Check ((Code (Envelope (Bot 'cmd tool.go {"title":"File_Copier"}'))) -eq "wrong_tool") "tool.go on File_Copier is wrong_tool"
Check ((Code (Envelope (Bot 'cmd tool.go {"title":"IP_Lookup"}'))) -eq "bad_args") "IP_Lookup with no input is bad_args"
Check ((Code (Envelope (Bot 'cmd tool.edit {"pid":999999}'))) -eq "no_task") "tool.edit on no task is no_task"

if ($failed) { Write-Host "SCENARIO cmdtoolgo FAILED"; exit 1 } else { Write-Host "SCENARIO cmdtoolgo PASSED"; exit 0 }
