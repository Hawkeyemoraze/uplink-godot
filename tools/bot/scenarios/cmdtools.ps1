# Tool commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdtools.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Without a hacked computer it checks tools.list and the refusals (not_connected,
# bad_args, no_task, wrong_screen on a login screen). The full copy, delete, log delete and close path runs
# in the smoke mode cmdtools, which can force an account.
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

$list = Envelope (Bot "cmd tools.list")
Check ($null -ne $list -and $list.ok -and $null -ne $list.result.tasks) "tools.list answers"

$state = Envelope (Bot "cmd connection.state")
if ($state -and $state.ok -and $state.result.connected) { Bot "cmd connection.disconnect" | Out-Null }
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Copier","file":0}'))) -eq "not_connected") "tool.run when idle is not_connected"
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Copier"}'))) -eq "bad_args") "tool.run without file or log is bad_args"
Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Copier","file":0,"log":0}'))) -eq "bad_args") "tool.run with file and log is bad_args"
Check ((Code (Envelope (Bot 'cmd tool.deliver {"pid":-5}'))) -eq "no_task") "tool.deliver without a task is no_task"
Check ((Code (Envelope (Bot 'cmd tool.close {"pid":-5}'))) -eq "no_task") "tool.close without a task is no_task"

# the first known computer: its first screen is not a file server
$links = Envelope (Bot "cmd links.list")
if ($links -and $links.ok -and @($links.result.links).Count -gt 0) {
    $l = @($links.result.links)[0]
    $c = Envelope (Bot ('cmd connection.connect {"ip":"' + $l.ip + '","hops":0}'))
    if ($c -and $c.ok) {
        Start-Sleep -Milliseconds 800
        Check ((Code (Envelope (Bot 'cmd tool.run {"title":"File_Copier","file":0}'))) -eq "wrong_screen") "tool.run file off a file server is wrong_screen ($($l.computer))"
        Bot "cmd connection.disconnect" | Out-Null
    }
} else { Write-Host "skip  no known computer" }

if ($failed) { Write-Host "SCENARIO cmdtools FAILED"; exit 1 } else { Write-Host "SCENARIO cmdtools PASSED"; exit 0 }
