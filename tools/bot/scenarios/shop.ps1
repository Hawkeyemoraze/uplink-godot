# Shop commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md, shop.*).
#   tools\bot\scenarios\shop.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Lists software and hardware, checks the error codes, and buys the
# cheapest program the agent does not own if the balance allows it (a real purchase).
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

$sw = Envelope (Bot "cmd shop.software.list")
Check ($null -ne $sw -and $sw.ok -and @($sw.result.items).Count -gt 0) "shop.software.list has items"
$hw = Envelope (Bot "cmd shop.hardware.list")
Check ($null -ne $hw -and $hw.ok -and @($hw.result.items).Count -gt 0) "shop.hardware.list has items"

$unknown = Envelope (Bot 'cmd shop.software.buy {"title":"No_Such_Tool"}')
Check ($null -ne $unknown -and -not $unknown.ok -and $unknown.error.code -eq "unknown_title") "an unknown title is refused"
$noVersion = Envelope (Bot 'cmd shop.software.buy {"title":"Password_Breaker","version":99}')
Check ($null -ne $noVersion -and $noVersion.error.code -eq "no_version") "a missing version is refused"

$state = Envelope (Bot "cmd game.state")
$balance = if ($state) { [int]$state.result.balance } else { 0 }
$pick = $null
if ($sw) {
    foreach ($item in $sw.result.items) {
        if ($item.owned -or $item.type -eq 9 -or $item.type -eq 5 -or $item.type -eq 6) { continue }
        $v = $item.versions[0]
        if ($v.cost -le $balance -and ($null -eq $pick -or $v.cost -lt $pick.cost)) { $pick = [pscustomobject]@{ title = $item.title; cost = $v.cost } }
    }
}
if ($pick) {
    $buy = Envelope (Bot ("cmd shop.software.buy {""title"":""" + $pick.title + """}"))
    $ok = $null -ne $buy -and ($buy.ok -or $buy.error.code -eq "no_memory")
    Check $ok ("buying " + $pick.title + " succeeds or reports no_memory")
    if ($buy -and $buy.ok) {
        Check ([int]$buy.result.cost -eq [int]$pick.cost) "the price paid is the listed price"
        $events = Bot "events 0"
        Check ($events -match '"type":"shop\.bought"') "the purchase is reported as shop.bought"
    }
} else {
    Write-Host "skip  no affordable program to buy"
}

if ($failed) { Write-Host "SCENARIO shop FAILED"; exit 1 } else { Write-Host "SCENARIO shop PASSED"; exit 0 }
