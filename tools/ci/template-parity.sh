#!/usr/bin/env bash
# ReImagined (phase 2, server templates): checks that the random-server templates (public access
# server, access terminal, internal services machine, central mainframe, bank, file server, personal
# computer, voice phone system) build the same computers from data (data/servertemplates/vanilla.json)
# as from the C++ functions in WorldGenerator.
#   tools/ci/template-parity.sh [build/linux/bin] [build/template-parity]
# 1. tools/dev/extract-server-templates.py --check: the JSON is what worldgenerator.cpp gives.
# 2. Two worlds (seeds 1 and 2) run the bot command "world template-parity seeds=3" inside core_world_dump:
#    for every kind, company size (both sides of every MINCOMPANYSIZE_* / MAXCOMPANYSIZE_* threshold)
#    and seed: build with the C++, describe, undo; the same from data; once more with the C++ (control).
#    Any difference fails. Every kind must also have been built from data while the world was made.
# 3. A world with RI_TEMPLATES_FROM_CODE=1 must build no template from data.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/template-parity}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR"
export UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
KINDS="publicaccess terminal internal mainframe bank fileserver personal voicephone"

fail=0
python3 -I "$ROOT/tools/dev/extract-server-templates.py" --check || fail=1

run() {   # run <name> <seed> <from code 0|1> <bot commands>
    local dir="$OUT_DIR/$1"; mkdir -p "$dir/home"
    HOME="$dir/home" UPLINK_SEED=$2 RI_TEMPLATES_FROM_CODE=$3 timeout 600 \
        xvfb-run -a -s "-screen 0 1024x768x24" "$BIN_DIR/core_world_dump" "$BIN_DIR" "$dir/out.txt" "$4" > "$dir/console.log" 2>&1
    local rc=$?
    local log; log=$(find "$dir/home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$dir/debug.log"
    if [ $rc -ne 0 ] || [ ! -s "$dir/out.txt" ]; then
        echo "FAIL $1: core_world_dump exit $rc"; tail -n 30 "$dir/debug.log" "$dir/console.log" 2>/dev/null; return 1
    fi
    # Data problems (a bad template field, a template that built nothing) are worth seeing even when it passes.
    grep -h 'DATA : .*servertemplates' "$dir/console.log" "$dir/debug.log" 2>/dev/null | sort -u | sed "s/^/  [$1] /" || true
}

for seed in 1 2; do
    name=world$seed
    if run $name $seed 0 "world templates;world template-parity seeds=3"; then
        out="$OUT_DIR/$name/out.txt"
        grep -E '^(DIFF|UNREPEATABLE|NOT_FROM_DATA|    )' "$out" | head -60
        grep -E '^kind\|' "$out" | sed "s/^/  [$name] /"
        summary=$(grep '^template-parity ' "$out")
        echo "[$name] $summary"
        case "$summary" in *result=PASS*) ;; *) fail=1 ;; esac
        for k in $KINDS; do
            if ! grep -qE "^template\[$k\] data=[1-9]" "$out"; then
                echo "FAIL [$name] the world built no $k server from data: $(grep "^template\[$k\]" "$out" || echo 'template not loaded')"; fail=1
            fi
        done
    else
        fail=1
    fi
done

# The switch: with RI_TEMPLATES_FROM_CODE=1 every template comes from the C++.
if run fromcode 1 1 "world templates"; then
    out="$OUT_DIR/fromcode/out.txt"
    echo "[fromcode] $(head -1 "$out")"
    if ! head -1 "$out" | grep -q 'from_code=1' || grep -qE '^template\[.*\] data=[1-9]' "$out"; then
        echo "FAIL [fromcode] RI_TEMPLATES_FROM_CODE=1 still built templates from data"; fail=1
    fi
else
    fail=1
fi

if [ $fail -ne 0 ]; then echo "TEMPLATE PARITY FAILED (details in $OUT_DIR)"; exit 1; fi
echo "TEMPLATE PARITY PASSED"
