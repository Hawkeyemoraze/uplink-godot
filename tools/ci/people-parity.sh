#!/usr/bin/env bash
# ReImagined (phase 2, people): checks that people and agents come out the same from data
# (data/people/vanilla.json) as from the C++ (WorldGenerator::GeneratePerson / GenerateAgent,
# RecordGenerator, NameGenerator).
#   tools/ci/people-parity.sh [build/linux/bin] [build/people-parity]
# 1. tools/dev/extract-people.py --check: the JSON is what the C++ gives.
# 2. Two worlds (seeds 1 and 2) run the bot command "world people-parity seeds=3" inside core_world_dump:
#    for every kind (person, agent, records for each age threshold and rating, player records) and seed:
#    generate with the C++, describe everything created, undo; the same from data; once more with the
#    C++ (control). Any difference fails. The world itself must also have been built from data.
# 3. A world with RI_PEOPLE_FROM_CODE=1 must build nothing from data.
# 4. A world whose data/people is replaced by an empty file falls back to the C++ with one warning.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/people-parity}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR"
export UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}

fail=0
python3 -I "$ROOT/tools/dev/extract-people.py" --check || fail=1

run() {   # run <name> <seed> <from code 0|1> <bot commands>   (BIN_DIR may be overridden per call)
    local dir="$OUT_DIR/$1"; mkdir -p "$dir/home"
    HOME="$dir/home" UPLINK_SEED=$2 RI_PEOPLE_FROM_CODE=$3 timeout 600 \
        xvfb-run -a -s "-screen 0 1024x768x24" "$BIN_DIR/core_world_dump" "$BIN_DIR" "$dir/out.txt" "$4" > "$dir/console.log" 2>&1
    local rc=$?
    local log; log=$(find "$dir/home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$dir/debug.log"
    if [ $rc -ne 0 ] || [ ! -s "$dir/out.txt" ]; then
        echo "FAIL $1: core_world_dump exit $rc"; tail -n 30 "$dir/debug.log" "$dir/console.log" 2>/dev/null; return 1
    fi
    # Data problems (a bad section, a name file that cannot be opened) are worth seeing even when it passes.
    grep -h 'DATA : people' "$dir/console.log" "$dir/debug.log" 2>/dev/null | sort -u | sed "s/^/  [$1] /" || true
}

for seed in 1 2; do
    name=world$seed
    if run $name $seed 0 "world people;world people-parity seeds=3"; then
        out="$OUT_DIR/$name/out.txt"
        grep -E '^(DIFF|UNREPEATABLE|NOT_FROM_DATA|    )' "$out" | head -60
        grep -E '^kind\|' "$out" | sed "s/^/  [$name] /"
        summary=$(grep '^people-parity ' "$out")
        echo "[$name] $summary"
        case "$summary" in *result=PASS*) ;; *) fail=1 ;; esac
        if [ "$(grep -c '^section\[.*\]=data' "$out")" != 8 ]; then
            echo "FAIL [$name] not every section loaded from data:"; grep '^section\[' "$out"; fail=1
        fi
        built=$(grep '^built ' "$out")
        echo "[$name] world $built"
        if ! echo "$built" | grep -qE 'people=[1-9][0-9]* agents=[1-9][0-9]* records=[1-9][0-9]* player=1'; then
            echo "FAIL [$name] the world did not make its people, agents and player records from data"; fail=1
        fi
    else
        fail=1
    fi
done

# The switch: with RI_PEOPLE_FROM_CODE=1 everything comes from the C++.
if run fromcode 1 1 "world people"; then
    out="$OUT_DIR/fromcode/out.txt"
    echo "[fromcode] $(head -1 "$out") $(grep '^built ' "$out")"
    if ! head -1 "$out" | grep -q 'from_code=1' || ! grep -q '^built people=0 agents=0 records=0 player=0 name_lists=0' "$out"; then
        echo "FAIL [fromcode] RI_PEOPLE_FROM_CODE=1 still built people from data"; fail=1
    fi
else
    fail=1
fi

# Missing data: a copy of the bin folder (links) whose data/people/vanilla.json has no "people" object.
# The world must still be made (from the C++), with one warning.
nb="$OUT_DIR/nodata-bin"; mkdir -p "$nb/data/people"
for f in "$BIN_DIR"/*; do [ "$(basename "$f")" = data ] || ln -s "$f" "$nb/"; done
for f in "$BIN_DIR"/data/*; do [ "$(basename "$f")" = people ] || ln -s "$f" "$nb/data/"; done
echo '{ "format": 1 }' > "$nb/data/people/vanilla.json"
if BIN_DIR="$nb" run nodata 1 0 "world people"; then
    out="$OUT_DIR/nodata/out.txt"
    warnings=$(grep -h 'DATA : people' "$OUT_DIR/nodata/console.log" "$OUT_DIR/nodata/debug.log" 2>/dev/null | sort -u | wc -l)
    echo "[nodata] $(head -1 "$out") $(grep '^built ' "$out") warnings=$warnings"
    if ! grep -q '^built people=0 agents=0 records=0 player=0' "$out" || [ "$warnings" != 1 ]; then
        echo "FAIL [nodata] without people data the world must come from the C++ with one warning"; fail=1
    fi
else
    fail=1
fi

if [ $fail -ne 0 ]; then echo "PEOPLE PARITY FAILED (details in $OUT_DIR)"; exit 1; fi
echo "PEOPLE PARITY PASSED"
