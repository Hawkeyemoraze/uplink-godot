# Hardware shop commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\hwshop.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Lists gateway parts, checks the error codes, and buys the cheapest
# part that fits if the balance allows it (a real purchase: the engineer is booked).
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

$hw = Envelope (Bot "cmd hardware.list")
Check ($null -ne $hw -and $hw.ok -and @($hw.result.items).Count -gt 0) "hardware.list has parts"
$noReason = @($hw.result.items | Where-Object { -not $_.can_buy -and -not $_.reason }).Count
Check ($noReason -eq 0) "every refused part says why"

$unknown = Envelope (Bot 'cmd hardware.buy {"item":"No Such Part"}')
Check ($null -ne $unknown -and -not $unknown.ok -and $unknown.error.code -eq "not_for_sale") "an unknown part is refused"

$pick = $hw.result.items | Where-Object { $_.can_buy } | Sort-Object { [int]$_.cost } | Select-Object -First 1
if ($pick) {
    $buy = Envelope (Bot ("cmd hardware.buy {""item"":""" + $pick.title + """}"))
    Check ($null -ne $buy -and $buy.ok -and [int]$buy.result.cost -eq [int]$pick.cost) ("buying " + $pick.title + " costs the listed price")
    $after = Envelope (Bot "cmd hardware.list")
    Check (@($after.result.pending | Where-Object { $_.title -eq $pick.title }).Count -gt 0) "the engineer is booked"
    $events = Bot "events 0"
    Check ($events -match '"type":"shop\.bought"') "the purchase is reported as shop.bought"
} else {
    Write-Host "skip  no affordable part fits this gateway"
}

if ($failed) { Write-Host "SCENARIO hwshop FAILED"; exit 1 } else { Write-Host "SCENARIO hwshop PASSED"; exit 0 }
