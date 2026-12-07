# UTF-8 text scenario for a running game under bot control (docs/reimagined/TEXT.md).
#   tools\bot\scenarios\text.ps1 -Dir C:\temp\bot
# Needs a running game (an agent need not be logged in). Checks that every converted text field keeps a long
# UTF-8 text through its own save and load, and prints the places where the engine still cut text.
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$probes = Bot "text probes"
$count = if ($probes -match "(?m)^probes=(\d+)") { [int]$Matches[1] } else { 0 }
Check ($count -gt 0) "text probes are registered ($count)"
$rt = Bot "text roundtrip"; Write-Host $rt.Trim()
Check ($rt -match "(?m)^probes=$count ok=$count") "every text field keeps 640 bytes of UTF-8 through save and load"
$cuts = Bot "text cuts"; Write-Host $cuts.Trim()
Check ($cuts -match "(?m)^cuts=\d+") "the cut counter answers"

if ($failed) { Write-Host "SCENARIO text FAILED"; exit 1 } else { Write-Host "SCENARIO text PASSED"; exit 0 }
