# JSON save blocks scenario for a running game under bot control (docs/reimagined/SAVES.md, "JSON blocks").
#   tools\bot\scenarios\savejson.ps1 -Dir C:\temp\bot
# Needs a logged-in agent. Checks that the JSON blocks are registered, that CORE.meta names the agent,
# and that every JSON block survives a write -> load -> write round trip byte for byte.
[CmdletBinding()]
param([Parameter(Mandatory = $true)] [string] $Dir)
$ErrorActionPreference = "Stop"
$bot = Join-Path $PSScriptRoot "..\bot.ps1"
function Bot([string]$cmd) { (& $bot -Dir $Dir -Raw $cmd) -join "`n" }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok    $what" } else { Write-Host "FAIL  $what"; $script:failed = $true }
}
$failed = $false

$state = Bot "state"
$handle = if ($state -match "(?m)^handle=(.+)$") { $Matches[1].Trim() } else { "" }
Check ($handle -ne "") "an agent is logged in ($handle)"
$list = Bot "savejson list"
Check ($list -match "json\|CORE\.meta\|v1") "CORE.meta is a registered JSON block"
Check ($list -match "ext\|CORE\.json\|v1") "CORE.json is a registered extension block"
$meta = Bot "savejson dump CORE.meta"
Check ($meta -match [regex]::Escape("""handle"": ""$handle""")) "CORE.meta names the agent"
$rt = Bot "savejson roundtrip"; Write-Host $rt.Trim()
Check ($rt -match "roundtrip=same" -and $rt -match "failed=0") "every JSON block round-trips"

if ($failed) { Write-Host "SCENARIO savejson FAILED"; exit 1 } else { Write-Host "SCENARIO savejson PASSED"; exit 0 }
