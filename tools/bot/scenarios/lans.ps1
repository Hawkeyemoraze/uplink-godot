# Random LANs scenario for a running game under bot control (docs/reimagined/MODDING.md, "Random LANs").
#   tools\bot\scenarios\lans.ps1 -Dir C:\temp\bot
# Needs a logged-in agent (a world made in this session, so the build counts are filled in). Checks that
# the random-LAN data loads from data/lantemplates/, that the world built its LANs from data, and that
# LANs, layouts and systems build the same from data as from the C++ (bot command "world lan-parity",
# the same check as tools/ci/lan-parity.sh).
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$report = Bot "world lans"
Check ($report -match "(?m)^lans from_code=0 computers=1 systems=13 layouts=10") "LAN data loaded (1 computer, 13 systems, 10 layouts), not forced to the C++"
foreach ($part in @("computer:random", "layout:difficulty0", "layout:level0", "layout:level1", "system:router", "system:terminal")) {
    Check ($report -match "(?m)^lan\[$part\] ") "$part is loaded"
}
Check ($report -match "(?m)^lan\[computer:random\] data=[1-9]") "the world built its LANs from data"
$parity = Bot "world lan-parity seeds=1"
$summary = ($parity -split "`n" | Where-Object { $_ -match "^lan-parity " }) -join ""
Write-Host $summary
($parity -split "`n" | Where-Object { $_ -match "^(DIFF|UNREPEATABLE|NOT_FROM_DATA|UNCOVERED|    )" } | Select-Object -First 20) | ForEach-Object { Write-Host $_ }
Check ($summary -match "result=PASS") "data LANs build the same as the C++"

if ($failed) { Write-Host "SCENARIO lans FAILED"; exit 1 } else { Write-Host "SCENARIO lans PASSED"; exit 0 }
