#!/usr/bin/env bash
# ReImagined (Godot shell): runs gdUnit4 suites without the full godot-linux.sh pipeline.
#   tools/dev/godot-test.sh [res://tests/test_shell_wm.gd ...]   (default: res://tests)
# Uses GODOT_BIN, else build/godot/Godot_v4.4.1-stable_linux.x86_64 (godot-linux.sh fetches it),
# and needs godot/project/addons/gdUnit4 (godot-linux.sh copies it there; not committed).
# Fails on a script error or when no test ran, like godot-linux.sh.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
GODOT_BIN=${GODOT_BIN:-$ROOT/build/godot/Godot_v4.4.1-stable_linux.x86_64}
cd "$ROOT/godot/project"
[ -f addons/gdUnit4/plugin.cfg ] || { echo "error: addons/gdUnit4 missing (run tools/ci/godot-linux.sh once)"; exit 2; }
"$GODOT_BIN" --headless --path . --import > /tmp/godot-test-import.log 2>&1 || true
args=()
for s in "${@:-res://tests}"; do args+=(-a "$s"); done
log=$(mktemp)
UPLINK_SEED=${UPLINK_SEED:-1} UPLINK_NO_DIALOGS=1 SDL_AUDIODRIVER=dummy timeout 300 \
    "$GODOT_BIN" --headless --path . -s res://addons/gdUnit4/bin/GdUnitCmdTool.gd --ignoreHeadlessMode -c "${args[@]}" 2>&1 \
    | sed 's/\x1b\[[0-9;]*m//g' > "$log"
rm -rf reports
grep -E 'FAILED|ERROR|Parse Error|Overall Summary|line [0-9]+' "$log" | grep -v 'GDExtension dynamic library\|uplink.gdextension\|FileAccess::exists' | head -60
if grep -qE 'SCRIPT ERROR|Parse Error' "$log" || ! grep -qE 'Overall Summary: *[1-9][0-9]* tests cases \| 0 errors \| 0 failures' "$log"; then
    echo "FAIL (full log: $log)"; exit 1
fi
echo "PASS"
