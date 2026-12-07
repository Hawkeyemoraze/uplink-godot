# Mission texts scenario for a running game under bot control (docs/reimagined/MODDING.md, "Mission texts").
#   tools\bot\scenarios\missiontexts.ps1 -Dir C:\temp\bot
# Needs a logged-in agent and the English locale. Checks that the vanilla contract texts load from
# data/missiontexts/ and that every vanilla mission kind posts the same contract with the data text as
# with the C++ text (bot command "mission text-parity", the same check as tools/ci/missiontext-parity.sh).
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$texts = Bot "mission texts"
Check ($texts -match "(?m)^kinds=15 ") "15 vanilla kinds have texts from data"
Check ($texts -match "(?m)^kind\|steal_single\|") "steal_single is among them"
$parity = Bot "mission text-parity seeds=3"
$summary = ($parity -split "`n" | Where-Object { $_ -match "^text-parity " }) -join ""
Write-Host $summary
($parity -split "`n" | Where-Object { $_ -match "^(DIFF|UNREPEATABLE|    )" } | Select-Object -First 20) | ForEach-Object { Write-Host $_ }
Check ($summary -match "result=PASS") "data texts give the same contracts as the C++ texts"

if ($failed) { Write-Host "SCENARIO missiontexts FAILED"; exit 1 } else { Write-Host "SCENARIO missiontexts PASSED"; exit 0 }
