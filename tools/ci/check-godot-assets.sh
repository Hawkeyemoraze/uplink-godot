#!/usr/bin/env bash
# ReImagined (Godot shell): checks godot/project/assets/manifest.json: every entry exists and
# every model is a glTF/GLB that GLTFDocument parses (docs/reimagined/GODOT_SHELL.md, "Apps and assets").
#   tools/ci/check-godot-assets.sh [manifest]     (default res://assets/manifest.json)
# Uses GODOT_BIN, else build/godot/Godot_v4.4.1-stable_linux.x86_64 (tools/ci/godot-linux.sh fetches it).
# Exit 0 = clean, 1 = problems (listed), 2 = setup error.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
GODOT_BIN=${GODOT_BIN:-$ROOT/build/godot/Godot_v4.4.1-stable_linux.x86_64}
[ -x "$GODOT_BIN" ] || { echo "error: Godot not found at $GODOT_BIN (set GODOT_BIN)"; exit 2; }
cd "$ROOT/godot/project"
user_args=()
[ $# -gt 0 ] && user_args=(-- "--manifest=$1")
log=$(mktemp)
SDL_AUDIODRIVER=dummy timeout 120 "$GODOT_BIN" --headless --path . -s res://tools/check_assets.gd "${user_args[@]}" > "$log" 2>&1
rc=$?
grep -E '^(models|icons|scenes|[a-z_]+): [0-9]+ |^problem: |^problems=|SCRIPT ERROR|Parse Error' "$log"
if grep -qE 'SCRIPT ERROR|Parse Error' "$log" || ! grep -q '^problems=' "$log"; then
    echo "FAIL: the check script did not run cleanly (full log: $log)"; exit 2
fi
rm -f "$log"
if [ $rc -ne 0 ]; then echo "FAIL"; exit 1; fi
echo "PASS"
