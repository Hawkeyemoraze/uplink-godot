#!/usr/bin/env bash
# ReImagined (phase 2, random LANs): checks that the random LANs build the same from data
# (data/lantemplates/vanilla.json) as from the C++ of LanGenerator (langenerator.cpp).
#   tools/ci/lan-parity.sh [build/linux/bin] [build/lan-parity]
# 1. tools/dev/extract-lan-templates.py --check: the JSON is what langenerator.cpp gives.
# 2. Two worlds (seeds 1 and 2) run the bot command "world lan-parity seeds=3" inside core_world_dump: whole
#    LANs for company sizes on both sides of every difficulty step, every cluster layout (every variant)
#    and difficulty, every system type at security 0 to 3; each built with the C++, described, undone;
#    from data; with the C++ again (control). Any difference fails. The world itself must have built its
#    LANs (computer and the five cluster levels) from data.
# 3. A world with RI_LANS_FROM_CODE=1 must build nothing from data.
# 4. A mod that removes the level1 layout and disables the hub system: the world falls back to the C++
#    for those with one DATA warning each, and whole LANs still match.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/lan-parity}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR"
export UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}

fail=0
python3 -I "$ROOT/tools/dev/extract-lan-templates.py" --check || fail=1

run() {   # run <name> <seed> <from code 0|1> <bot commands> [mods dir]
    local dir="$OUT_DIR/$1"; mkdir -p "$dir/home"
    HOME="$dir/home" UPLINK_SEED=$2 RI_LANS_FROM_CODE=$3 UPLINK_MODS_DIR="${5:-}" timeout 900 \
        xvfb-run -a -s "-screen 0 1024x768x24" "$BIN_DIR/core_world_dump" "$BIN_DIR" "$dir/out.txt" "$4" > "$dir/console.log" 2>&1
    local rc=$?
    local log; log=$(find "$dir/home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$dir/debug.log"
    if [ $rc -ne 0 ] || [ ! -s "$dir/out.txt" ]; then
        echo "FAIL $1: core_world_dump exit $rc"; tail -n 30 "$dir/debug.log" "$dir/console.log" 2>/dev/null; return 1
    fi
    grep -h 'DATA : .*lantemplates' "$dir/console.log" "$dir/debug.log" 2>/dev/null | sort -u | sed "s/^/  [$1] /" || true
}

summary_ok() {   # summary_ok <name>
    local out="$OUT_DIR/$1/out.txt"
    grep -E '^(DIFF|UNREPEATABLE|NOT_FROM_DATA|UNCOVERED|    )' "$out" | head -60
    local summary; summary=$(grep '^lan-parity ' "$out")
    echo "[$1] $summary"
    case "$summary" in *result=PASS*) return 0 ;; *) return 1 ;; esac
}

for seed in 1 2; do
    name=world$seed
    if run $name $seed 0 "world lans;world lan-parity seeds=3"; then
        out="$OUT_DIR/$name/out.txt"
        grep -E '^case\|' "$out" | sed "s/^/  [$name] /"
        summary_ok $name || fail=1
        for part in computer:random layout:level0 layout:level1 layout:level2 layout:level3 layout:level4 system:router system:terminal; do
            if ! grep -qE "^lan\[$part\] data=[1-9]" "$out"; then
                echo "FAIL [$name] the world built no $part from data: $(grep -F "lan[$part]" "$out" | head -1 || echo 'not loaded')"; fail=1
            fi
        done
    else
        fail=1
    fi
done

# The switch: with RI_LANS_FROM_CODE=1 everything comes from the C++.
if run fromcode 1 1 "world lans"; then
    out="$OUT_DIR/fromcode/out.txt"
    echo "[fromcode] $(head -1 "$out")"
    if ! head -1 "$out" | grep -q 'from_code=1' || grep -qE '^lan\[.*\] data=[1-9]' "$out"; then
        echo "FAIL [fromcode] RI_LANS_FROM_CODE=1 still built LANs from data"; fail=1
    fi
else
    fail=1
fi

# Fallback: a mod removes one layout and disables one system.
mods="$OUT_DIR/mods"; mkdir -p "$mods/lan-fallback/data/lantemplates"
cat > "$mods/lan-fallback/mod.json" <<'JSON'
{ "format": 1, "id": "lan-fallback", "name": "LAN fallback test", "version": "1", "enabled": true }
JSON
cat > "$mods/lan-fallback/data/lantemplates/fallback.json" <<'JSON'
{ "format": 1,
  "layouts": [ { "id": "level1", "remove": true } ],
  "systems": [ { "id": "hub", "enabled": false } ] }
JSON
if run fallback 1 0 "world lans;world lan-parity seeds=2 lan" "$mods"; then
    out="$OUT_DIR/fallback/out.txt"
    summary_ok fallback || fail=1
    log="$OUT_DIR/fallback/debug.log"
    for what in 'LAN layout "level1" is missing' 'LAN system "hub" is disabled'; do
        n=$(grep -cF "$what" "$log" 2>/dev/null || true)
        if [ "${n:-0}" != 1 ]; then echo "FAIL [fallback] expected one DATA warning '$what', found ${n:-0}"; fail=1; fi
    done
    if ! grep -qE '^lan\[layout:level1\] data=0 code=[1-9].* missing' "$out" || ! grep -qE '^lan\[system:hub\] data=0 code=[1-9].* disabled' "$out"; then
        echo "FAIL [fallback] level1 and hub did not fall back to the C++"; grep -E 'level1|hub' "$out"; fail=1
    fi
else
    fail=1
fi

if [ $fail -ne 0 ]; then echo "LAN PARITY FAILED (details in $OUT_DIR)"; exit 1; fi
echo "LAN PARITY PASSED"
