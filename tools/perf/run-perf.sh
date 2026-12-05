#!/usr/bin/env bash
# ReImagined: run the "perf" measuring mode (docs/reimagined/PERFORMANCE.md).
#
#   tools/perf/run-perf.sh [BIN_DIR] [OUT_DIR] [PREFIX COMMAND...]
#
# Environment: UPLINK_SEED (fix the world), RI_PERF_DAYS (default 30), RI_PERF_STEP
# (game seconds a step, default 303), RI_PERF_FRAMES (default 200). A prefix command
# runs the game under a profiler, for example:
#   UPLINK_SEED=101 tools/perf/run-perf.sh build/linux/bin build/perf perf record -g -o build/perf.data
# Results: OUT_DIR/perf.log; the plain save after the run is OUT_DIR/perf-end.sav
# (compare two builds with tools/perf/savecmp.py).
set -uo pipefail
BIN=$(realpath "${1:-build/linux/bin}"); OUT=$(realpath -m "${2:-build/perf}")
shift 2 2>/dev/null || shift $#
rm -rf "$OUT"; mkdir -p "$OUT/home"
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy} RI_PERF_OUT="$OUT"
( cd "$BIN" && HOME="$OUT/home" xvfb-run -a -s "-screen 0 1024x768x24" "$@" ./uplink -graphics_fullscreen \
    --smoketest=perf "--smoketest-out=$OUT" --smoketest-timeout=1500 > "$OUT/console.log" 2>&1 )
rc=$?
cat "$OUT/perf.log" 2>/dev/null
echo "exit code $rc"
exit $rc
