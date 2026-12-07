# Bank commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\bankcmds.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Connects to the agent's bank, opens a second account, moves 1c into it.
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
$failed = $false

$acc = Envelope (Bot 'cmd bank.accounts')
Check ($null -ne $acc -and $acc.ok -and @($acc.result.items).Count -ge 1) "bank.accounts lists the agent's account"
if ($acc -and $acc.ok -and @($acc.result.items).Count -ge 1) {
    $first = $acc.result.items[0]
    $ip = [string]$first.ip
    $from = [string]$first.account
    $null = Bot 'cmd connection.disconnect'
    $conn = Envelope (Bot ('cmd connection.connect {"ip":"' + $ip + '","hops":0}'))
    Check ($null -ne $conn -and $conn.ok) "connected to the bank"
    $name = "Scenario " + (Get-Random -Maximum 100000)
    $open = Envelope (Bot ('cmd bank.open {"name":"' + $name + '","password":"bot"}'))
    Check ($null -ne $open -and $open.ok) "bank.open opened an account"
    if ($open -and $open.ok) {
        $to = [string]$open.result.account
        $t = Envelope (Bot ('cmd bank.transfer {"from_ip":"' + $ip + '","from_account":"' + $from + '","to_ip":"' + $ip + '","to_account":"' + $to + '","amount":1}'))
        Check ($null -ne $t -and $t.ok -and [int]$t.result.amount -eq 1) "bank.transfer moved 1c"
        $big = Envelope (Bot ('cmd bank.transfer {"from_ip":"' + $ip + '","from_account":"' + $from + '","to_ip":"' + $ip + '","to_account":"' + $to + '","amount":999999999}'))
        Check ($null -ne $big -and -not $big.ok -and $big.error.code -eq "no_money") "an overdraft is refused"
    }
    $null = Bot 'cmd connection.disconnect'
}

if ($failed) { Write-Host "SCENARIO bankcmds FAILED"; exit 1 } else { Write-Host "SCENARIO bankcmds PASSED"; exit 0 }
