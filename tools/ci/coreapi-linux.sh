#!/usr/bin/env bash
# ReImagined (core API): runs tests/coreapi/core_api_test, the game driven through
# libuplink_core with a hidden window and bot commands only.
#   tools/ci/coreapi-linux.sh [build/linux/bin] [build/coreapi]
set -uo pipefail
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/coreapi}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR/home"
export UPLINK_SEED=${UPLINK_SEED:-1} UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
HOME="$OUT_DIR/home" timeout 180 xvfb-run -a -s "-screen 0 1024x768x24" \
    "$BIN_DIR/core_api_test" "$BIN_DIR" > "$OUT_DIR/console.log" 2>&1
rc=$?
log=$(find "$OUT_DIR/home" -name debug.log | head -1)
[ -n "$log" ] && cp "$log" "$OUT_DIR/debug.log"
grep -E '^(ok|FAIL) |CORE API TEST' "$OUT_DIR/debug.log" 2>/dev/null || tail -n 40 "$OUT_DIR/console.log"
[ $rc -ne 0 ] && { echo "--- debug.log tail ---"; tail -n 40 "$OUT_DIR/debug.log" 2>/dev/null; }
exit $rc
