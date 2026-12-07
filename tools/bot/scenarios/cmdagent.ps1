# Agent commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdagent.ps1 -Dir C:\temp\bot
# Needs a logged-in agent with a few hundred credits. Lists software, mail, missions and the shop,
# checks the error codes, buys the cheapest plain program it can afford and checks it shows up in
# software.list and as an agent.balance event with minus its price.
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
function Cmd([string]$name, [string]$json = "") {
    if ($json) { return Envelope (Bot "cmd $name $json") }
    return Envelope (Bot "cmd $name")
}
function Code($reply) { if ($null -eq $reply -or $reply.ok) { return "" } else { return $reply.error.code } }
$failed = $false

$state = Cmd "game.state"
Check ($null -ne $state -and $state.ok -and $state.result.running) "game.state: an agent is logged in"
$balance = if ($state) { [int]$state.result.balance } else { 0 }

$sw = Cmd "software.list"
Check ($null -ne $sw -and $sw.ok -and [int]$sw.result.memory -gt 0) "software.list reports gateway memory"
$mail = Cmd "messages.list"
Check ($null -ne $mail -and $mail.ok) "messages.list answers"
if ($mail -and $mail.ok -and @($mail.result.items).Count -gt 0) {
    $first = @($mail.result.items)[0]
    $read = Cmd "message.read" ('{"index":' + $first.index + '}')
    Check ($null -ne $read -and $read.ok -and $read.result.subject -eq $first.subject) "message.read returns the listed mail"
}
$missions = Cmd "missions.list"
Check ($null -ne $missions -and $missions.ok) "missions.list answers"
$heat = Cmd "agent.heat" '{"top":5}'
Check ($null -ne $heat -and $heat.ok -and $null -ne $heat.result.total) "agent.heat reports a total"

Check ((Code (Cmd "message.read" '{"index":9999}')) -eq "no_message") "message.read: no_message"
Check ((Code (Cmd "mission.complete" '{"index":9999}')) -eq "no_mission") "mission.complete: no_mission"
Check ((Code (Cmd "software.run" '{"title":"No_Such_Program"}')) -eq "not_owned") "software.run: not_owned"
Check ((Code (Cmd "shop.buy" '{"title":"No_Such_Program"}')) -eq "not_for_sale") "shop.buy: not_for_sale"
Check ((Code (Cmd "shop.buy" '{}')) -eq "bad_args") "shop.buy without a title: bad_args"

# the cheapest plain program not owned yet
$shop = Cmd "shop.list"
Check ($null -ne $shop -and $shop.ok -and @($shop.result.items).Count -gt 0) "shop.list has items"
$pick = $null
if ($shop -and $shop.ok) {
    $pick = @($shop.result.items) |
        Where-Object { -not $_.owned -and @("hudupgrade", "bypasser", "lantool") -notcontains $_.software_type -and @($_.versions).Count -gt 0 } |
        Sort-Object { [int](@($_.versions)[0].cost) } | Select-Object -First 1
}
if ($null -eq $pick) {
    Write-Host "skip  nothing plain and unowned for sale"
} elseif ([int](@($pick.versions)[0].cost) -gt $balance) {
    $poor = Cmd "shop.buy" ('{"title":"' + $pick.title + '"}')
    Check ((Code $poor) -eq "no_money") "shop.buy with too little money: no_money"
} else {
    $cursor = (Cmd "events.since").result.next
    $buy = Cmd "shop.buy" ('{"title":"' + $pick.title + '"}')
    Check ($null -ne $buy -and $buy.ok) "shop.buy $($pick.title)"
    if ($buy -and $buy.ok) {
        $owned = Cmd "software.list"
        Check (@($owned.result.items | Where-Object { $_.title -eq $pick.title -and [int]$_.version -eq [int]$buy.result.version }).Count -gt 0) "the purchase is in software.list"
        $ev = Cmd "events.since" ('{"since":' + $cursor + '}')
        Check (@($ev.result.events | Where-Object { $_.type -eq "agent.balance" -and [int]$_.data.change -eq -[int]$buy.result.cost }).Count -gt 0) "agent.balance reports the price"
    }
}

if ($failed) { Write-Host "SCENARIO cmdagent FAILED"; exit 1 } else { Write-Host "SCENARIO cmdagent PASSED"; exit 0 }
