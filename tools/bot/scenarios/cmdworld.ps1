# World commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdworld.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Reads the gateway, sets and restores the game speed (pause keeps the
# session), reads the market, checks the error codes, buys one share of the cheapest trading
# company it can afford and sells it again (stock.trade events), reads news, rivals and trace,
# and saves the agent (game.saved).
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
function Events([string]$cursor) { return @((Cmd "events.since" ('{"since":' + $cursor + '}')).result.events) }
$failed = $false

$state = Cmd "game.state"
Check ($null -ne $state -and $state.ok -and $state.result.running) "game.state: an agent is logged in"

$gw = Cmd "gateway.state"
Check ($null -ne $gw -and $gw.ok -and $gw.result.model.name -and [int]$gw.result.cpu.speed -gt 0) "gateway.state: model and CPU"
Check ($null -ne $gw -and $gw.ok -and [int]$gw.result.modem.speed -gt 0 -and @($gw.result.hardware).Count -gt 0) "gateway.state: modem and hardware"

# speed: set, refuse, pause (still a session), restore
$speed = Cmd "game.speed"
Check ($null -ne $speed -and $speed.ok) "game.speed reads"
$original = if ($speed -and $speed.ok) { [int]$speed.result.speed } else { 1 }
$cursor = (Cmd "events.since").result.next
$fast = Cmd "game.speed" '{"speed":2}'
Check ($null -ne $fast -and $fast.ok -and $fast.result.name -eq "fast") "game.speed 2 = fast"
Check ((Code (Cmd "game.speed" '{"speed":9}')) -eq "bad_speed") "game.speed 9: bad_speed"
$paused = Cmd "game.speed" '{"speed":0}'
Check ($null -ne $paused -and $paused.ok -and $paused.result.name -eq "paused") "game.speed 0 pauses"
$st = Cmd "game.state"
Check ($null -ne $st -and $st.ok -and $st.result.running) "paused: game.state still running"
$null = Cmd "game.speed" ('{"speed":' + [Math]::Max(1, $original) + '}')
$ev = Events $cursor
Check (@($ev | Where-Object { $_.type -eq "game.speed" }).Count -ge 3) "game.speed events"
Check (@($ev | Where-Object { $_.type -like "session.*" }).Count -eq 0) "pausing did not end the session"

# market
$sum = Cmd "econ.summary"
Check ($null -ne $sum -and $sum.ok) "econ.summary answers"
$list = Cmd "econ.companies"
Check ($null -ne $list -and $list.ok -and @($list.result.companies).Count -gt 0) "econ.companies lists companies"
$news = Cmd "econ.news" '{"limit":5}'
Check ($null -ne $news -and $news.ok) "econ.news answers"
Check ((Code (Cmd "econ.company" '{"name":"No Such Company"}')) -eq "unknown_company") "econ.company: unknown_company"
Check ((Code (Cmd "stock.buy" '{"company":"No Such Company","qty":1}')) -eq "unknown_company") "stock.buy: unknown_company"
$pick = $null
if ($list -and $list.ok) {
    $pick = @($list.result.companies) | Where-Object { $_.trading -and [double]$_.price -ge 1.5 -and [int]$_.owned -eq 0 } |
        Sort-Object { [double]$_.price } | Select-Object -First 1
}
if ($null -eq $pick) {
    Write-Host "skip  no trading company without a holding"
} else {
    $name = $pick.name | ConvertTo-Json
    Check ((Code (Cmd "stock.buy" ('{"company":' + $name + ',"qty":0}'))) -eq "bad_qty") "stock.buy qty 0: bad_qty"
    Check ((Code (Cmd "stock.sell" ('{"company":' + $name + ',"qty":1}'))) -eq "no_shares") "stock.sell without shares: no_shares"
    $quote = Cmd "stock.quote" ('{"company":' + $name + '}')
    Check ($null -ne $quote -and $quote.ok -and [double]$quote.result.price -gt 0) "stock.quote $($pick.name)"
    if ($quote -and $quote.ok -and [int]$quote.result.max_affordable -ge 1) {
        $cursor = (Cmd "events.since").result.next
        $buy = Cmd "stock.buy" ('{"company":' + $name + ',"qty":1}')
        Check ($null -ne $buy -and $buy.ok -and [int]$buy.result.owned -eq 1) "stock.buy 1 $($pick.name)"
        $pf = Cmd "stock.portfolio"
        Check (@($pf.result.holdings | Where-Object { $_.company -eq $pick.name -and [int]$_.shares -eq 1 }).Count -eq 1) "the share is in stock.portfolio"
        $sell = Cmd "stock.sell" ('{"company":' + $name + ',"qty":1}')
        Check ($null -ne $sell -and $sell.ok -and [int]$sell.result.owned -eq 0) "stock.sell 1"
        $ev = Events $cursor
        Check (@($ev | Where-Object { $_.type -eq "stock.trade" -and $_.data.company -eq $pick.name }).Count -eq 2) "two stock.trade events"
        Check (@($ev | Where-Object { $_.type -eq "agent.transaction" }).Count -ge 2) "agent.transaction events for the trades"
    } else {
        Check ((Code (Cmd "stock.buy" ('{"company":' + $name + ',"qty":1}'))) -eq "no_money") "stock.buy without money: no_money"
    }
}

$rivals = Cmd "rivals.list"
Check ($null -ne $rivals -and $rivals.ok) "rivals.list answers"
$trace = Cmd "trace.state"
Check ($null -ne $trace -and $trace.ok -and [int]$trace.result.cpu -gt 0) "trace.state answers"

$cursor = (Cmd "events.since").result.next
$save = Cmd "game.save"
Check ($null -ne $save -and $save.ok -and [int]$save.result.bytes -gt 1024) "game.save writes the profile"
Check (@(Events $cursor | Where-Object { $_.type -eq "game.saved" }).Count -ge 1) "game.saved event"

if ($failed) { Write-Host "SCENARIO cmdworld FAILED"; exit 1 } else { Write-Host "SCENARIO cmdworld PASSED"; exit 0 }
