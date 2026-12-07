# Server templates scenario for a running game under bot control (docs/reimagined/MODDING.md, "Server templates").
#   tools\bot\scenarios\servertemplates.ps1 -Dir C:\temp\bot
# Needs a logged-in agent (a world made in this session, so the build counts are filled in). Checks that
# the eight random-server templates load from data/servertemplates/, that the world built every kind
# from data, and that each kind builds the same computer from data as from the C++ (bot command
# "world template-parity", the same check as tools/ci/template-parity.sh).
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$report = Bot "world templates"
Check ($report -match "(?m)^templates=8 from_code=0") "8 server templates loaded from data, not forced to the C++"
foreach ($kind in @("publicaccess", "terminal", "internal", "mainframe", "bank", "fileserver", "personal", "voicephone")) {
    Check ($report -match "(?m)^template\[$kind\] ") "template $kind is loaded"
}
Check ($report -match "(?m)^template\[internal\] data=[1-9]") "the world built internal services machines from data"
$parity = Bot "world template-parity seeds=2"
$summary = ($parity -split "`n" | Where-Object { $_ -match "^template-parity " }) -join ""
Write-Host $summary
($parity -split "`n" | Where-Object { $_ -match "^(DIFF|UNREPEATABLE|NOT_FROM_DATA|    )" } | Select-Object -First 20) | ForEach-Object { Write-Host $_ }
Check ($summary -match "result=PASS") "data templates build the same computers as the C++"

if ($failed) { Write-Host "SCENARIO servertemplates FAILED"; exit 1 } else { Write-Host "SCENARIO servertemplates PASSED"; exit 0 }
