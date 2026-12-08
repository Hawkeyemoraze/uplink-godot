# Gateway memory scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdmemory.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks software.list slots and the tool.run {memory} refusals without deleting
# anything (the timed session that follows keeps the agent as it was). The deletion runs in the smoke mode cmdmemory.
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
$sw = Envelope (Bot "cmd software.list")
Check ($null -ne $sw -and $sw.ok) "software.list answers"
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Deleter","memory":0,"file":0}'))) -eq "bad_args") "memory and file together is bad_args"
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Deleter","memory":100000}'))) -eq "no_file") "a memory slot past the end is no_file"

if ($failed) { Write-Host "SCENARIO cmdmemory FAILED"; exit 1 } else { Write-Host "SCENARIO cmdmemory PASSED"; exit 0 }
