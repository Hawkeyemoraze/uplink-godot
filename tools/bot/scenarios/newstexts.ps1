# News texts scenario for a running game under bot control (docs/reimagined/MODDING.md, "News texts").
#   tools\bot\scenarios\newstexts.ps1 -Dir C:\temp\bot
# Needs a logged-in agent and the English locale. Checks that the news story texts load from
# data/newstexts/ and that every story NewsGenerator writes (hacked, destroyed, stolen, deleted,
# arrested) reads the same with the data text as with the C++ text (bot command "news text-parity",
# the same check as tools/ci/newstext-parity.sh). The check writes and removes its own stories.
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$texts = Bot "news texts"
Check ($texts -match "(?m)^kinds=8 ") "8 story kinds have texts from data"
Check ($texts -match "(?m)^kind\|arrested\|") "arrested is among them"
$parity = Bot "news text-parity seeds=4"
$summary = ($parity -split "`n" | Where-Object { $_ -match "^text-parity " }) -join ""
Write-Host $summary
($parity -split "`n" | Where-Object { $_ -match "^(DIFF|UNREPEATABLE|skip|    )" } | Select-Object -First 20) | ForEach-Object { Write-Host $_ }
Check ($summary -match "result=PASS") "data texts give the same stories as the C++ texts"
Check ($summary -match "never=- ") "every story kind was written"
Check ($summary -match "nodata=- ") "every story kind has data texts"

if ($failed) { Write-Host "SCENARIO newstexts FAILED"; exit 1 } else { Write-Host "SCENARIO newstexts PASSED"; exit 0 }
