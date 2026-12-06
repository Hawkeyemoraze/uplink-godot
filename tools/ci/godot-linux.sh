#!/usr/bin/env bash
# ReImagined (Godot front end): fetches Godot and godot-cpp (pinned below), builds the
# extension against libuplink_core, and runs the Godot bot smoke test headless, then once
# in a real (Xvfb) window for a screenshot. docs/reimagined/GODOT.md.
#   tools/ci/godot-linux.sh [build/linux/bin] [build/godot]
# Needs network access to github.com. Set GODOT_BIN to use a Godot you already have.
set -euo pipefail
GODOT_VERSION=${GODOT_VERSION:-4.4.1-stable}
GODOT_CPP_REF=${GODOT_CPP_REF:-godot-4.4-stable}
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
    HOME="$home" timeout 240 xvfb-run -a -s "-screen 0 1440x900x24" "$GODOT_BIN" "$@" > "$OUT_DIR/$name/console.log" 2>&1
    local rc=$?
    set -e
    local log; log=$(find "$home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$OUT_DIR/$name/debug.log"
    echo "== $name (exit $rc)"
    cat "$OUT_DIR/$name/console.log" "$OUT_DIR/$name/debug.log" 2>/dev/null | grep -E '^(ok|FAIL) |GODOT BOT SMOKE|ERROR|SCRIPT ERROR' || true
    if [ $rc -ne 0 ]; then
        echo "--- console.log tail ---"; tail -n 40 "$OUT_DIR/$name/console.log"
        echo "--- debug.log tail ---"; tail -n 30 "$OUT_DIR/$name/debug.log" 2>/dev/null || true
    fi
    return $rc
}

fail=0
run headless --headless --path project -- --bot-smoke --game-dir="$BIN_DIR" || fail=1
if [ "${GODOT_WINDOWED:-1}" = "1" ]; then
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
