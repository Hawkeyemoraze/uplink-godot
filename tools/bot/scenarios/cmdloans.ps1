# Bank account / loans screen scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdloans.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks the bank screen command refusals without connecting anywhere (the timed
# session that follows keeps the agent as it was). The login, the loan and the repayment run in the smoke mode cmdloans.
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
$accounts = Envelope (Bot "cmd bank.accounts")
Check ($null -ne $accounts -and $accounts.ok -and @($accounts.result.items).Count -ge 1) "bank.accounts lists the agent's account"
if ($state -and $state.ok -and -not $state.result.connected) {
    Check ((Code (Envelope (Bot "cmd bank.account"))) -eq "not_connected") "bank.account while not connected is not_connected"
    Check ((Code (Envelope (Bot 'cmd bank.loan {"amount":100}'))) -eq "not_connected") "bank.loan while not connected is not_connected"
} elseif ($state -and $state.ok) {
    $screen = Envelope (Bot "cmd remote.screen")
    if ($screen -and $screen.ok -and $screen.result.kind -ne "loans" -and $screen.result.kind -ne "account") {
        Check ((Code (Envelope (Bot 'cmd bank.loan {"amount":100}'))) -eq "wrong_screen") "bank.loan off a bank's Loans screen is wrong_screen"
    }
}

if ($failed) { Write-Host "SCENARIO cmdloans FAILED"; exit 1 } else { Write-Host "SCENARIO cmdloans PASSED"; exit 0 }
