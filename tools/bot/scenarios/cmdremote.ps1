# Remote screen commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdremote.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Without a known password it can only check the refusals: not_connected when idle,
# then on the first known computer that shows a login screen: wrong_screen for menu/back, refused for a wrong
# password. The full login and menu path runs in the smoke mode cmdremote, which can force an account.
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
if ($state -and $state.ok -and $state.result.connected) { Bot "cmd connection.disconnect" | Out-Null }
Check ((Code (Envelope (Bot 'cmd remote.menu {"option":0}'))) -eq "not_connected") "remote.menu when idle is not_connected"
Check ((Code (Envelope (Bot 'cmd remote.login {"password":"x"}'))) -eq "not_connected") "remote.login when idle is not_connected"
Check ((Code (Envelope (Bot "cmd remote.menu"))) -eq "bad_args") "remote.menu without option is bad_args"

$links = Envelope (Bot "cmd links.list")
$tried = $false
if ($links -and $links.ok) {
    foreach ($l in $links.result.links) {
        $c = Envelope (Bot ('cmd connection.connect {"ip":"' + $l.ip + '","hops":0}'))
        if (-not ($c -and $c.ok)) { continue }
        Start-Sleep -Milliseconds 800
        $s = Envelope (Bot "cmd remote.screen")
        if ($s -and $s.ok -and ($s.result.kind -eq "userid" -or $s.result.kind -eq "password")) {
            Check ((Code (Envelope (Bot 'cmd remote.menu {"option":0}'))) -eq "wrong_screen") "remote.menu on a login screen is wrong_screen ($($l.computer))"
            $bad = Envelope (Bot 'cmd remote.login {"user":"nobody-ri","password":"not-the-password-ri"}')
            Check ((Code $bad) -eq "refused") "a wrong password is refused"
            $tried = $true
        }
        Bot "cmd connection.disconnect" | Out-Null
        if ($tried) { break }
    }
}
if (-not $tried) { Write-Host "skip  no known computer shows a login screen" }

if ($failed) { Write-Host "SCENARIO cmdremote FAILED"; exit 1 } else { Write-Host "SCENARIO cmdremote PASSED"; exit 0 }
