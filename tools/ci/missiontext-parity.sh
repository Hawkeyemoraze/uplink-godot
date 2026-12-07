#!/usr/bin/env bash
# ReImagined (phase 2, mission texts): checks that the vanilla mission kinds post exactly the same
# contracts with their text from data (data/missiontexts/vanilla.json) as with the C++ text.
#   tools/ci/missiontext-parity.sh [build/linux/bin] [build/missiontext-parity]
# 1. tools/dev/extract-mission-texts.py --check: the JSON is what missiongenerator.cpp gives.
# 2. Two worlds (seeds 1 and 2) run the bot command "mission text-parity seeds=10" inside core_world_dump:
#    for every kind and seed, generate with the C++ text, describe, undo; the same with the data
#    text; once more with the C++ text (control). Any difference fails.
# 3. A world with RI_MISSIONTEXT_FROM_CODE=1 must take no text from data.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/missiontext-parity}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR"
export UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}

fail=0
python3 -I "$ROOT/tools/dev/extract-mission-texts.py" --check || fail=1

run() {   # run <name> <seed> <from code 0|1> <bot commands>
    local dir="$OUT_DIR/$1"; mkdir -p "$dir/home"
    HOME="$dir/home" UPLINK_SEED=$2 RI_MISSIONTEXT_FROM_CODE=$3 timeout 600 \
        xvfb-run -a -s "-screen 0 1024x768x24" "$BIN_DIR/core_world_dump" "$BIN_DIR" "$dir/out.txt" "$4" > "$dir/console.log" 2>&1
    local rc=$?
    local log; log=$(find "$dir/home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$dir/debug.log"
    if [ $rc -ne 0 ] || [ ! -s "$dir/out.txt" ]; then
        echo "FAIL $1: core_world_dump exit $rc"; tail -n 30 "$dir/debug.log" "$dir/console.log" 2>/dev/null; return 1
    fi
    # Data problems (a bad mission text, a fallback to the C++ text) are worth seeing even when it passes.
    grep -h 'DATA : .*missiontexts' "$dir/console.log" "$dir/debug.log" 2>/dev/null | sort -u | sed "s/^/  [$1] /" || true
}

for seed in 1 2; do
    name=world$seed
    if run $name $seed 0 "mission texts;mission text-parity seeds=10"; then
        grep -E '^(DIFF|UNREPEATABLE|    )' "$OUT_DIR/$name/out.txt" | head -60
        summary=$(grep '^text-parity ' "$OUT_DIR/$name/out.txt")
        echo "[$name] $summary"
        case "$summary" in *result=PASS*) ;; *) fail=1 ;; esac
        if grep -q '^kinds=0 ' "$OUT_DIR/$name/out.txt"; then echo "FAIL [$name] no mission texts loaded from data"; fail=1; fi
    else
        fail=1
    fi
done

# The switch: with RI_MISSIONTEXT_FROM_CODE=1 the world's own contracts take nothing from data.
if run fromcode 1 1 "mission texts"; then
    line=$(head -1 "$OUT_DIR/fromcode/out.txt")
    echo "[fromcode] $line"
    case "$line" in *"from_code=1 applied=0 "*) ;; *) echo "FAIL [fromcode] RI_MISSIONTEXT_FROM_CODE=1 still used data texts"; fail=1 ;; esac
else
    fail=1
fi

if [ $fail -ne 0 ]; then echo "MISSION TEXT PARITY FAILED (details in $OUT_DIR)"; exit 1; fi
echo "MISSION TEXT PARITY PASSED"
