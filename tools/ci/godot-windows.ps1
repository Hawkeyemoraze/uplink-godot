# ReImagined (Godot front end, Windows): builds the extension against uplink_core.dll and runs
# the gdUnit4 suites and the Godot bot smoke test headless and in a real window, like
# tools/ci/godot-linux.sh does on Linux (docs/reimagined/GODOT.md).
#
#   tools\ci\godot-windows.ps1 [-BuildDir build\windows-x64] [-Config RelWithDebInfo] [-OutDir build\godot] [-SkipBuild] [-NoWindow]
#
# Needs: the CMake build with -DUPLINK_BUILD_CORE=ON (uplink_core.dll), Visual Studio (C++ workload),
# Python with SCons (python -m pip install --user scons), network access to github.com the first time.
# Saves and logs go to a throwaway UPLINK_USER_DIR under OutDir, never to %APPDATA%.
[CmdletBinding(PositionalBinding = $false)]
param(
    [string] $BuildDir = "build\windows-x64",
    [string] $Config   = "RelWithDebInfo",
    [string] $OutDir   = "build\godot",
    [switch] $SkipBuild,
    [switch] $NoWindow,
    [int]    $TimeoutSec = 240
)
$ErrorActionPreference = "Stop"
$GodotVersion = "4.4.1-stable"
$GodotCppRef  = "godot-4.4-stable"
$GdUnitCommit = "c924c7a01129b346453dd65f8d59e46613658832"   # gdUnit4 v5.1.1, the last line for Godot 4.4

$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
Set-Location $root
$binDir = (Resolve-Path (Join-Path $BuildDir "bin\$Config")).Path
$libDir = (Resolve-Path (Join-Path $BuildDir $Config)).Path   # uplink_core.lib, the import library
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path
$proj = Join-Path $root "godot\project"

# Godot itself
$godot = Join-Path $OutDir "Godot_v${GodotVersion}_win64_console.exe"
if ($env:GODOT_BIN) { $godot = $env:GODOT_BIN }
if (-not (Test-Path $godot)) {
    $zip = Join-Path $OutDir "godot.zip"
    $ProgressPreference = "SilentlyContinue"
    Invoke-WebRequest "https://github.com/godotengine/godot/releases/download/$GodotVersion/Godot_v${GodotVersion}_win64.exe.zip" -OutFile $zip
    Expand-Archive $zip -DestinationPath $OutDir -Force
}

if (-not $SkipBuild) {
    $ErrorActionPreference = "Continue"   # Windows PowerShell 5.1 turns git's stderr into errors
    if (-not (Test-Path "godot\godot-cpp\SConstruct")) {
        git clone -q --depth 1 --branch $GodotCppRef https://github.com/godotengine/godot-cpp godot\godot-cpp
    }
    if (-not (Test-Path "$proj\addons\gdUnit4\plugin.cfg")) {
        $src = Join-Path $OutDir "gdunit4-src"
        if (Test-Path $src) { Remove-Item -Recurse -Force $src }
        New-Item -ItemType Directory -Force -Path $src, "$proj\addons" | Out-Null
        git -C $src init -q
        git -C $src fetch -q --depth 1 https://github.com/MikeSchulze/gdUnit4 $GdUnitCommit
        git -C $src checkout -q FETCH_HEAD
        Copy-Item -Recurse -Force "$src\addons\gdUnit4" "$proj\addons\"
    }
    $ErrorActionPreference = "Stop"
    # SCons needs the MSVC environment: run it from a batch file that calls vcvars64.
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw "Visual Studio with the C++ workload not found" }
    $bat = Join-Path $OutDir "scons-build.bat"
    @(
        "@echo off",
        "call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul || exit /b 1",
        "cd /d `"$root\godot`"",
        "python -m SCons -j$([Environment]::ProcessorCount) platform=windows target=template_debug use_mingw=no `"core_dir=$binDir`" `"core_lib_dir=$libDir`""
    ) | Set-Content -Encoding ASCII $bat
    & "$env:ComSpec" /d /c "`"$bat`""
    if ($LASTEXITCODE -ne 0) { throw "extension build failed" }
}

# uplink_core.dll and the DLLs it needs sit next to the extension, where Godot looks for them.
New-Item -ItemType Directory -Force -Path "$proj\bin" | Out-Null
Copy-Item "$binDir\*.dll" "$proj\bin\" -Force

# The editor records extensions on import; do it here so a plain run loads them.
$ErrorActionPreference = "Continue"
& $godot --headless --path $proj --import *> (Join-Path $OutDir "import.log")
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path "$proj\.godot" | Out-Null
$extList = "$proj\.godot\extension_list.cfg"
if (-not ((Test-Path $extList) -and (Select-String -Quiet -Path $extList -Pattern "uplink.gdextension"))) {
    Set-Content -Encoding ASCII $extList "res://uplink.gdextension"
}

if (-not $env:UPLINK_SEED) { $env:UPLINK_SEED = "1" }
$env:UPLINK_NO_DIALOGS = "1"
$env:UPLINK_GAME_DIR = $binDir   # main.gd's default is the Linux build folder; the gdUnit4 suites read this
if (-not $env:SDL_AUDIODRIVER) { $env:SDL_AUDIODRIVER = "dummy" }

function Invoke-GodotRun {
    [CmdletBinding(PositionalBinding = $false)]
    param([Parameter(Mandatory)] [string] $Name, [Parameter(Mandatory)] [string[]] $GodotArgs)
    $dir = Join-Path $OutDir $Name
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    $home_ = Join-Path $dir "home"
    New-Item -ItemType Directory -Force -Path $home_ | Out-Null
    $env:UPLINK_USER_DIR = $home_
    # Arguments with spaces need quotes: Start-Process joins them with plain spaces.
    $quoted = $GodotArgs | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }
    # The core sends stdout to its debug.log with its own C runtime, and on Windows the game's own
    # writes there overwrite the lines Godot printed (the smoke results). Godot keeps its own log too.
    $quoted = @("--log-file", "`"$(Join-Path $dir "godot.log")`"") + $quoted
    $p = Start-Process -FilePath $godot -ArgumentList $quoted -NoNewWindow -PassThru `
        -RedirectStandardOutput (Join-Path $dir "console.log") -RedirectStandardError (Join-Path $dir "stderr.log")
    $null = $p.Handle
    if (-not $p.WaitForExit($TimeoutSec * 1000)) { $p.Kill(); $rc = 124 } else { $rc = $p.ExitCode }
    $log = Get-ChildItem $home_ -Recurse -Filter debug.log -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($log) { Copy-Item $log.FullName (Join-Path $dir "debug.log") }
    Write-Host "== $Name (exit $rc)"
    $all = @("console.log", "stderr.log", "godot.log", "debug.log") | ForEach-Object { Join-Path $dir $_ } | Where-Object { Test-Path $_ }
    $all | ForEach-Object { Get-Content $_ } | ForEach-Object { $_ -replace "\x1b\[[0-9;]*m", "" } |
        Set-Content -Encoding UTF8 (Join-Path $dir "all.log")
    Select-String -Path (Join-Path $dir "all.log") -Pattern '^(ok|FAIL) |GODOT BOT SMOKE|ERROR|SCRIPT ERROR|PASSED|FAILED|Overall Summary|Exit code' |
        ForEach-Object { Write-Host $_.Line }
    if ($rc -ne 0) { Write-Host "--- all.log tail ---"; Get-Content (Join-Path $dir "all.log") -Tail 40 | ForEach-Object { Write-Host $_ } }
    return $rc
}

$fail = 0
$rc = Invoke-GodotRun -Name gdunit -GodotArgs @("--headless", "--path", $proj, "-s", "res://addons/gdUnit4/bin/GdUnitCmdTool.gd",
    "--ignoreHeadlessMode", "-c", "-a", "res://tests")
if ($rc -ne 0) { $fail = 1 }
# gdUnit4 exits 0 when a suite fails to parse or no test runs: require a summary with tests and no script errors.
$gd = Join-Path $OutDir "gdunit\all.log"
if ((Select-String -Quiet -Path $gd -Pattern 'SCRIPT ERROR|Parse Error') -or
    -not (Select-String -Quiet -Path $gd -Pattern 'Overall Summary: *[1-9][0-9]* tests cases \| 0 errors \| 0 failures')) {
    Write-Host "FAIL gdUnit4: script error, failed test or no tests ran (see $gd)"; $fail = 1
}
if (Test-Path "$proj\reports") {
    if (Test-Path "$OutDir\gdunit\reports") { Remove-Item -Recurse -Force "$OutDir\gdunit\reports" }
    Move-Item "$proj\reports" "$OutDir\gdunit\reports"
}
$rc = Invoke-GodotRun -Name headless -GodotArgs @("--headless", "--path", $proj, "--", "--bot-smoke", "--game-dir=$binDir")
if ($rc -ne 0) { $fail = 1 }
if (-not $NoWindow) {
    $rc = Invoke-GodotRun -Name windowed -GodotArgs @("--path", $proj, "--", "--bot-smoke", "--game-dir=$binDir",
        "--shot=$OutDir\windowed\desktop.png")
    if ($rc -ne 0) { $fail = 1 }
}
# The classic window must stay hidden in Godot: before the core synced the host's environment, it
# missed UPLINK_HIDDEN_WINDOW, opened a visible window and started the D3D11 presenter for it.
foreach ($n in @("headless", "windowed")) {
    $dl = Join-Path $OutDir "$n\debug.log"
    if ((Test-Path $dl) -and (Select-String -Quiet -Path $dl -Pattern "Direct3D 11 presenter")) {
        Write-Host "FAIL $n`: the core opened a visible classic window (Direct3D 11 presenter started in host mode)"; $fail = 1
    }
}
exit $fail
