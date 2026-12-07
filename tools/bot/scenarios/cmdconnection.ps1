# Connection and remote commands scenario for a running game under bot control (docs/reimagined/COMMANDS.md).
#   tools\bot\scenarios\cmdconnection.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks links.list, error codes, connection.connect through a bounce to a known
# computer (InterNIC first, else the first known link that accepts), connection.state, remote.screen,
# remote.files (same rows as the bot "files"), remote.logs, the connection.changed event and connection.disconnect.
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
function Cursor() {
    $head = Bot "events 999999999"
    if ($head -match "next=(\d+)") { return [long]$Matches[1] }
    return [long]0
}
$failed = $false

# start idle: a fresh agent may still be on a server
$state = Envelope (Bot "cmd connection.state")
Check ($null -ne $state -and $state.ok) "connection.state answers"
if ($state -and $state.result.connected) {
    $d = Envelope (Bot "cmd connection.disconnect")
    Check ($null -ne $d -and $d.ok) "connection.disconnect closes the open connection"
}
Check ((Code (Envelope (Bot "cmd connection.disconnect"))) -eq "not_connected") "disconnect when idle is not_connected"
Check ((Code (Envelope (Bot "cmd remote.files"))) -eq "not_connected") "remote.files when idle is not_connected"

# bad input
Check ((Code (Envelope (Bot "cmd connection.connect"))) -eq "bad_args") "connect without ip is bad_args"
Check ((Code (Envelope (Bot 'cmd connection.connect {"ip":"999.999.999.999.9"}'))) -eq "unknown_ip") "an unknown ip is unknown_ip"
Check ((Code (Envelope (Bot 'cmd connection.connect {"ip":"458.615.48.651","hops":-1}'))) -eq "bad_args") "negative hops is bad_args"

# known links: InterNIC first, then the rest in link order
$links = Envelope (Bot "cmd links.list")
Check ($null -ne $links -and $links.ok -and $links.result.count -gt 0) "links.list lists known addresses"
$none = Envelope (Bot 'cmd links.list {"filter":"no such name at all"}')
Check ($null -ne $none -and $none.ok -and $none.result.count -eq 0) "links.list filters"
$candidates = @()
if ($links -and $links.ok) {
    $candidates += @($links.result.links | Where-Object { $_.ip -eq "458.615.48.651" } | ForEach-Object { $_.ip })
    $candidates += @($links.result.links | Where-Object { $_.ip -ne "458.615.48.651" } | ForEach-Object { $_.ip })
}

$cursor = Cursor
$target = $null
$connect = $null
foreach ($ip in $candidates) {
    $connect = Envelope (Bot ('cmd connection.connect {"ip":"' + $ip + '","hops":1}'))
    if ($connect -and $connect.ok) { $target = $ip; break }
    $code = Code $connect
    if ($code -ne "offline" -and $code -ne "route_refused" -and $code -ne "is_gateway") { break }
}
Check ($null -ne $target) "connection.connect reaches a known computer ($target)"

if ($target) {
    $route = @($connect.result.route)
    Check ($route.Count -ge 2 -and $route[$route.Count - 1] -eq $target) "the route ends at the target"
    Check ((Code (Envelope (Bot ('cmd connection.connect {"ip":"' + $target + '"}')))) -eq "already_connected") "a second connect is already_connected"

    $state = Envelope (Bot "cmd connection.state")
    Check ($null -ne $state -and $state.result.connected -and $state.result.ip -eq $target) "connection.state shows the target"

    $screen = Envelope (Bot "cmd remote.screen")
    Check ($null -ne $screen -and $screen.ok -and $screen.result.ip -eq $target -and $screen.result.screen -ge 0) "remote.screen names the screen ($($screen.result.kind))"

    $files = Envelope (Bot "cmd remote.files")
    $botFiles = Bot "files"
    $botRows = ([regex]::Matches($botFiles, "(?m)^row=")).Count
    Check ($null -ne $files -and $files.ok -and @($files.result.rows).Count -eq $botRows) "remote.files has the bot's $botRows rows"

    $logs = Envelope (Bot "cmd remote.logs")
    Check ($null -ne $logs -and $logs.ok -and $logs.result.count -eq @($logs.result.logs).Count) "remote.logs lists the logs"

    $events = Bot "events $cursor"
    Check ($events -match '"type":"connection\.changed"' -and $events -match [regex]::Escape("""ip"":""$target""")) "connection.changed reports the connection"

    $d = Envelope (Bot "cmd connection.disconnect")
    Check ($null -ne $d -and $d.ok -and $d.result.ip -eq $target) "connection.disconnect closes it"
    $state = Envelope (Bot "cmd connection.state")
    Check ($null -ne $state -and -not $state.result.connected) "connection.state is idle again"
    Check ((Code (Envelope (Bot "cmd connection.disconnect"))) -eq "not_connected") "a second disconnect is not_connected"
}

if ($failed) { Write-Host "SCENARIO cmdconnection FAILED"; exit 1 } else { Write-Host "SCENARIO cmdconnection PASSED"; exit 0 }
