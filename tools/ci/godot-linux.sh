#!/usr/bin/env bash
# ReImagined (Godot front end): fetches Godot and godot-cpp (pinned below), builds the
# extension against libuplink_core, and runs the Godot bot smoke test headless, then once
# in a real (Xvfb) window for a screenshot. docs/reimagined/GODOT.md.
#   tools/ci/godot-linux.sh [build/linux/bin] [build/godot]
# Needs network access to github.com. Set GODOT_BIN to use a Godot you already have.
set -euo pipefail
GODOT_VERSION=${GODOT_VERSION:-4.4.1-stable}
GODOT_CPP_REF=${GODOT_CPP_REF:-godot-4.4-stable}
# gdUnit4 v5.1.1 (MIT), the last line that supports Godot 4.4. v6 needs Godot 4.5+.
GDUNIT_COMMIT=${GDUNIT_COMMIT:-c924c7a01129b346453dd65f8d59e46613658832}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/godot}")
mkdir -p "$OUT_DIR"
cd "$ROOT/godot"

if [ -z "${GODOT_BIN:-}" ]; then
    GODOT_BIN="$OUT_DIR/Godot_v${GODOT_VERSION}_linux.x86_64"
    if [ ! -x "$GODOT_BIN" ]; then
        curl -fsSL -o "$OUT_DIR/godot.zip" \
            "https://github.com/godotengine/godot/releases/download/${GODOT_VERSION}/Godot_v${GODOT_VERSION}_linux.x86_64.zip"
        unzip -o -q "$OUT_DIR/godot.zip" -d "$OUT_DIR"
        chmod +x "$GODOT_BIN"
    fi
fi
[ -d godot-cpp ] || git clone -q --depth 1 --branch "$GODOT_CPP_REF" https://github.com/godotengine/godot-cpp godot-cpp
if [ ! -f project/addons/gdUnit4/plugin.cfg ]; then
    rm -rf "$OUT_DIR/gdunit4-src" && mkdir -p "$OUT_DIR/gdunit4-src" project/addons
    git -C "$OUT_DIR/gdunit4-src" init -q
    git -C "$OUT_DIR/gdunit4-src" fetch -q --depth 1 https://github.com/MikeSchulze/gdUnit4 "$GDUNIT_COMMIT"
    git -C "$OUT_DIR/gdunit4-src" checkout -q FETCH_HEAD
    cp -r "$OUT_DIR/gdunit4-src/addons/gdUnit4" project/addons/
fi
command -v scons >/dev/null || python3 -m pip install -q scons

scons -j"$(nproc)" platform=linux target=template_debug core_dir="$BIN_DIR"
cp "$BIN_DIR/libuplink_core.so" project/bin/

# The editor normally records extensions on import; do it here so a plain run loads them.
"$GODOT_BIN" --headless --path project --import > "$OUT_DIR/import.log" 2>&1 || true
mkdir -p project/.godot
grep -qs 'uplink.gdextension' project/.godot/extension_list.cfg || echo 'res://uplink.gdextension' > project/.godot/extension_list.cfg

export UPLINK_SEED=${UPLINK_SEED:-1} UPLINK_NO_DIALOGS=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
run() {   # run <name> <godot args...>
    local name=$1; shift
    local home="$OUT_DIR/$name/home"
    rm -rf "$OUT_DIR/$name"; mkdir -p "$home"
    set +e
    HOME="$home" timeout "${RUN_TIMEOUT:-240}" xvfb-run -a -s "-screen 0 1440x900x24" "$GODOT_BIN" "$@" > "$OUT_DIR/$name/console.log" 2>&1
    local rc=$?
    set -e
    local log; log=$(find "$home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$OUT_DIR/$name/debug.log"
    echo "== $name (exit $rc)"
    cat "$OUT_DIR/$name/console.log" "$OUT_DIR/$name/debug.log" 2>/dev/null | grep -E '^(ok|FAIL) |GODOT BOT SMOKE|GODOT PLAYTHROUGH|GODOT PLAYTEST|ERROR|SCRIPT ERROR|PASSED|FAILED|Overall Summary|Exit code' || true
    if [ $rc -ne 0 ]; then
        echo "--- console.log tail ---"; tail -n 40 "$OUT_DIR/$name/console.log"
        echo "--- debug.log tail ---"; tail -n 30 "$OUT_DIR/$name/debug.log" 2>/dev/null || true
    fi
    return $rc
}

fail=0
# GODOT_PART=smoke (assets, gdUnit4, bot smoke, playthrough, windowed shot), playtests
# (scripts/playtests only) or all (default). CI runs the two parts as separate jobs.
part=${GODOT_PART:-all}
if [ "$part" != playtests ]; then
    # Every model, icon and scene in godot/project/assets/manifest.json exists and parses.
    GODOT_BIN="$GODOT_BIN" "$ROOT/tools/ci/check-godot-assets.sh" || fail=1
    # gdUnit4 suites in godot/project/tests (the core runs inside the test process).
    run gdunit --headless --path project -s res://addons/gdUnit4/bin/GdUnitCmdTool.gd \
        --ignoreHeadlessMode -c -a res://tests || fail=1
    # gdUnit4 exits 0 when a suite fails to parse or no test runs, so also require a summary
    # with at least one test case and no script errors.
    gd_log="$OUT_DIR/gdunit/all.log"
    cat "$OUT_DIR/gdunit/console.log" "$OUT_DIR/gdunit/debug.log" 2>/dev/null | sed 's/\x1b\[[0-9;]*m//g' > "$gd_log"
    if grep -qE 'SCRIPT ERROR|Parse Error' "$gd_log" \
        || ! grep -qE 'Overall Summary: *[1-9][0-9]* tests cases \| 0 errors \| 0 failures' "$gd_log"; then
        echo "FAIL gdUnit4: script error, failed test or no tests ran (see $gd_log)"; fail=1
    fi
    rm -rf "$OUT_DIR/gdunit/reports"; [ -d project/reports ] && mv project/reports "$OUT_DIR/gdunit/reports"
    run headless --headless --path project -- --bot-smoke --game-dir="$BIN_DIR" || fail=1
    # The bot playthrough: the opening contracts through the native apps only (scripts/playthrough.gd).
    RUN_TIMEOUT=600 run playthrough --headless --path project -- --playthrough --game-dir="$BIN_DIR" || fail=1
fi
if [ "$part" != smoke ]; then
    # Later playtests (contracts, tools, story): every project/scripts/playtests/*.gd but base.gd, with
    # cheats on for setup. GODOT_PLAYTESTS="a b" runs only those.
    for pt in ${GODOT_PLAYTESTS:-$(cd project/scripts/playtests && ls *.gd 2>/dev/null | sed 's/\.gd$//' | grep -vx base)}; do
        RI_CHEATS=1 RUN_TIMEOUT=${PLAYTEST_TIMEOUT:-1500} run "playtest-$pt" --headless --path project -- --playtest="$pt" --game-dir="$BIN_DIR" || fail=1
    done
fi
if [ "$part" != playtests ] && [ "${GODOT_WINDOWED:-1}" = "1" ]; then
    run windowed --path project --rendering-driver opengl3 -- --bot-smoke --game-dir="$BIN_DIR" \
        --shot="$OUT_DIR/windowed/desktop.png" || fail=1
fi
# The screenshot also goes into the job log (base64 between markers), so tools that can read
# logs but not artifacts can recover it: tools/ci/godot-shot-from-log.sh <job id> out.png
shot="$OUT_DIR/windowed/desktop.png"
if [ -f "$shot" ]; then
    echo "GODOT_SCREENSHOT_BEGIN"
    base64 -w 76 "$shot"
    echo "GODOT_SCREENSHOT_END"
fi
exit $fail
