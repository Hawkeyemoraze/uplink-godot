# People and agents scenario for a running game under bot control (docs/reimagined/MODDING.md, "People and agents").
#   tools\bot\scenarios\people.ps1 -Dir C:\temp\bot
# Needs a logged-in agent (a world made in this session, so the build counts are filled in). Checks that
# the eight people sections load from data/people/, that the world made its people and agents from data,
# and that people, agents and their records come out the same from data as from the C++ (bot command
# "world people-parity", the same check as tools/ci/people-parity.sh).
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$report = Bot "world people"
Check ($report -match "(?m)^people=8 from_code=0") "8 people sections loaded from data, not forced to the C++"
foreach ($section in @("names", "person", "agent", "social_security", "criminal", "academic", "financial", "player")) {
    Check ($report -match "(?m)^section\[$section\]=data") "section $section comes from data"
}
Check ($report -match "(?m)^built people=[1-9][0-9]* agents=[1-9][0-9]* records=[1-9]") "the world made its people and agents from data"
$parity = Bot "world people-parity seeds=2"
$summary = ($parity -split "`n" | Where-Object { $_ -match "^people-parity " }) -join ""
Write-Host $summary
($parity -split "`n" | Where-Object { $_ -match "^(DIFF|UNREPEATABLE|NOT_FROM_DATA|    )" } | Select-Object -First 20) | ForEach-Object { Write-Host $_ }
Check ($summary -match "result=PASS") "data people and agents come out the same as the C++"

if ($failed) { Write-Host "SCENARIO people FAILED"; exit 1 } else { Write-Host "SCENARIO people PASSED"; exit 0 }
