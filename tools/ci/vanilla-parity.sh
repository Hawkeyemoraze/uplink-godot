#!/usr/bin/env bash
# ReImagined (phase 2): checks that the original game's hand-made companies and servers come out
# the same whether they are built from data (data/servers/vanilla.json, data/companies/vanilla.json)
# or from the C++ generators (RI_VANILLA_FROM_CODE=1).
#   tools/ci/vanilla-parity.sh [build/linux/bin] [build/parity]
# Makes six worlds (data and code, seeds 1 to 3) with core_world_dump. A line whose value differs
# between seeds (in either build) is random (a password, a position, a random LAN) and is not
# compared; a line that is random in the code build but the same in all three data worlds is
# reported as a warning (data may have fixed something vanilla left random). Any other line
# that differs between data and code, or exists in only one of them, is a failure.
set -uo pipefail
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/parity}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR"
export UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}

dump() {   # dump <name> <seed> <from code 0|1>
    local dir="$OUT_DIR/$1"; mkdir -p "$dir/home"
    HOME="$dir/home" UPLINK_SEED=$2 RI_VANILLA_FROM_CODE=$3 timeout 180 \
        xvfb-run -a -s "-screen 0 1024x768x24" "$BIN_DIR/core_world_dump" "$BIN_DIR" "$dir/world.txt" > "$dir/console.log" 2>&1
    local rc=$?
    local log; log=$(find "$dir/home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$dir/debug.log"
    if [ $rc -ne 0 ] || [ ! -s "$dir/world.txt" ]; then
        echo "FAIL world dump $1 (exit $rc)"; tail -n 30 "$dir/debug.log" "$dir/console.log" 2>/dev/null; return 1
    fi
    # Data problems (a bad field, a missing company) are worth seeing even when the worlds match.
    grep -h '^DATA :' "$dir/debug.log" 2>/dev/null | grep -iE 'skip|unknown|must|names no|not exist|already|too long|off the map|ignored' \
        | sed "s/^/  [$1] /" || true
}

fail=0
for seed in 1 2 3; do
    dump data$seed $seed 0 || fail=1
    dump code$seed $seed 1 || fail=1
done
[ $fail -ne 0 ] && { echo "VANILLA PARITY FAILED"; exit 1; }

python3 -I - "$OUT_DIR" <<'PY'
import sys, os
out = sys.argv[1]
def load(name):
    d = {}
    for line in open(os.path.join(out, name, "world.txt"), encoding="latin-1"):
        line = line.rstrip("\n")
        if "=" in line:
            k, v = line.split("=", 1)
            d[k] = v
    return d
def varying(worlds):
    keys = set().union(*worlds)
    return {k for k in keys if any(k not in w for w in worlds) or len({w[k] for w in worlds}) > 1}
data = [load("data%d" % i) for i in (1, 2, 3)]
code = [load("code%d" % i) for i in (1, 2, 3)]
rdata, rcode = varying(data), varying(code)
keys = set().union(*data, *code)
diffs, warns = [], []
# Every vanilla group must really come from data in the data worlds, and from code in the others.
vkeys = sorted(k for k in keys if k.startswith("vanilla["))
if not vkeys:
    diffs.append(("vanilla[...]", "no report", "no report"))
for k in vkeys:
    for name, worlds, want in (("data", data, "data"), ("code", code, "code")):
        got = {w.get(k, "<missing>") for w in worlds}
        if got != {want}:
            diffs.append((k, "built from " + ",".join(sorted(got)) + " in the " + name + " worlds", "expected " + want))
keys -= set(vkeys)
for k in sorted(keys):
    if k in rcode and k not in rdata and k in data[0] and ".file[" not in k and ".log[" not in k and not k.endswith(".logs"):
        warns.append(k)
    if k in rdata or k in rcode:
        continue
    dv, cv = data[0].get(k, "<missing>"), code[0].get(k, "<missing>")
    if dv != cv:
        diffs.append((k, cv, dv))
with open(os.path.join(out, "diff.txt"), "w", encoding="latin-1") as f:
    for k, cv, dv in diffs:
        f.write(f"{k}\n  code: {cv}\n  data: {dv}\n")
print(f"compared {len(keys) - len(rdata | rcode)} fixed lines ({len(rdata | rcode)} random); groups: " + ", ".join(k[8:-1] for k in vkeys))
for k in warns[:10]:
    print(f"warn {k}: random in code, the same in every data world: {data[0].get(k, "<missing>")[:120]}")
for k, cv, dv in diffs[:40]:
    print(f"FAIL {k}\n       code: {cv[:200]}\n       data: {dv[:200]}")
if len(diffs) > 40:
    print(f"... {len(diffs) - 40} more in {out}/diff.txt")
print("VANILLA PARITY " + ("FAILED" if diffs else "PASSED"))
sys.exit(1 if diffs else 0)
PY
