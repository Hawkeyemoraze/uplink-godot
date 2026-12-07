#!/usr/bin/env bash
# ReImagined (phase 6, story beats in data): checks that the Revelation plot scenes do the same
# thing whether they run from data (data/plot/*.json, the plot interpreter) or from the C++ in
# plotgenerator.cpp (RI_PLOT_FROM_CODE=1).
#   tools/ci/plot-parity.sh [build/linux/bin] [build/plotparity]
# For each run (loyalty arc, arunmor, none; arc+ for the late act 5 branches; and flag runs for the
# act 1-3 branches: cancelled mail, visited sites, Maiden Flight, RevelationCore on the gateway; and the
# "_mail" runs for the replies to the player's mail) makes six worlds (data and code, seeds 1 to 3) and runs
# every scene in each with core_plot_dump ("plot run-all"), which records what each scene changed.
# RI_FROZEN_CLOCK=1 keeps real time out of world generation, so the same seed gives the same world:
# every line is compared seed by seed, random ones included (PLOT_PARITY_STRICT=0 only warns about
# lines that differ between seeds, for a build where the clock can't be frozen). Any other line that differs between data and
# code, or exists in only one of them, is a failure. Also: in the data worlds every scene listed by
# "plot data" must report "data" and every other scene "code"; in the code worlds all report "code".
# The same for the special missions ("plotmission[SPECIALMISSION_*]" report lines against "plot missions",
# data/plot/missions.json), and every mission in data must be built from data in at least one world.
# The "_mail" runs also mail ARC and Arunmor between the scenes (every reply branch of
# PlayerContactsARC / ARUNMOR); each "plotreply[ARC|ARUNMOR]" line must say "data" when that reply is
# in data (plotreplydata[...]) and "code" otherwise, and "code" in the code worlds. "arc_mail_complete" also
# puts the world in the states the IsMissionComplete_* checks look for (both branches of every check).
# Each "plotcomplete[SPECIALMISSION_*]" line must say "data" when that check is in data/plot/complete.json
# (plotcompletedata[...]) and "code" otherwise, "code" in the code worlds, and every check in data must
# run from data in at least one world.
set -uo pipefail
BIN_DIR=$(realpath "${1:-build/linux/bin}")
OUT_DIR=$(realpath -m "${2:-build/plotparity}")
rm -rf "$OUT_DIR"; mkdir -p "$OUT_DIR"
export UPLINK_NO_DIALOGS=1 UPLINK_HIDDEN_WINDOW=1 SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
start=$(date +%s)

dump() {   # dump <name> <loyalty> <seed> <from code 0|1>
    local dir="$OUT_DIR/$1"; mkdir -p "$dir/home"
    HOME="$dir/home" RI_FROZEN_CLOCK=1 UPLINK_SEED=$3 RI_PLOT_FROM_CODE=$4 timeout 180 \
        xvfb-run -a -s "-screen 0 1024x768x24" "$BIN_DIR/core_plot_dump" "$BIN_DIR" "$2" "$dir/plot.txt" > "$dir/console.log" 2>&1
    local rc=$?
    local log; log=$(find "$dir/home" -name debug.log | head -1)
    [ -n "$log" ] && cp "$log" "$dir/debug.log"
    if [ $rc -ne 0 ] || [ ! -s "$dir/plot.txt" ]; then
        echo "FAIL plot dump $1 (exit $rc)"; tail -n 30 "$dir/debug.log" "$dir/console.log" 2>/dev/null; return 1
    fi
    # Plot data problems (a bad field, an unknown action) are worth seeing even when the runs match.
    grep -hE '^(PLOT|DATA :)' "$dir/debug.log" 2>/dev/null | grep -iE 'skip|unknown|must|not exist|ignored|error' \
        | sed "s/^/  [$1] /" || true
}

fail=0
# A "_" in a run name stands for a space: "none_revelationfile" runs "plot run-all none revelationfile".
for loyalty in arc arunmor none arc+ arc_cancelsmail_visitsites_maidenflight none_revelationfile arunmor_maidenflight arc_mail arunmor_mail_backfire none_mail_backfire arc_mail_complete; do
    for seed in 1 2 3; do
        dump "$loyalty-data$seed" "${loyalty//_/ }" $seed 0 || fail=1
        dump "$loyalty-code$seed" "${loyalty//_/ }" $seed 1 || fail=1
    done
done
[ $fail -ne 0 ] && { echo "PLOT PARITY FAILED"; exit 1; }

python3 -I - "$OUT_DIR" "${PLOT_PARITY_STRICT:-1}" <<'PY'
import sys, os, re
out, strict = sys.argv[1], sys.argv[2] == "1"
SCENE = re.compile(r"plotscene\[(\d+\.\d+)\]=(\w+)")
MISSION = re.compile(r"^(?:scene\[[\d.]+\]|harness\[\w+\])\.(?:run\d+\.)?plotmission\[(\w+)\]$")
REPLY = re.compile(r"\.plotreply\[(\w+)\]$")
COMPLETE = re.compile(r"\.plotcomplete\[(\w+)\]$")

def load(name):
    d = {}
    for line in open(os.path.join(out, name, "plot.txt"), encoding="latin-1"):
        line = line.rstrip("\n")
        if "=" in line:
            k, v = line.split("=", 1)
            d[k] = v
    return d

def varying(runs):
    keys = set().union(*runs)
    return {k for k in keys if any(k not in r for r in runs) or len({r[k] for r in runs}) > 1}

diffs, warns, lines = [], [], []
listed_all, from_data = set(), set()
missions_all, missions_from_data, missions_built = set(), set(), set()
replies_all, reply_calls = set(), {"data": 0, "code": 0}
checks_all, checks_from_data, check_calls = set(), set(), {"data": 0, "code": 0}
for loyalty in "arc arunmor none arc+ arc_cancelsmail_visitsites_maidenflight none_revelationfile arunmor_maidenflight arc_mail arunmor_mail_backfire none_mail_backfire arc_mail_complete".split():
    data = [load("%s-data%d" % (loyalty, i)) for i in (1, 2, 3)]
    code = [load("%s-code%d" % (loyalty, i)) for i in (1, 2, 3)]
    for name, runs in (("data", data), ("code", code)):
        for i, r in enumerate(runs):
            if r.get("run-all") != "done":
                diffs.append((loyalty, "run-all", "%s world %d did not finish" % (name, i + 1), ""))

    # Which scenes come from data: "plotdata[A.S]=1" lines (bot "plot data") in the data worlds.
    listed = {k[9:-1] for r in data for k in r if k.startswith("plotdata[")}
    listed_all |= listed
    for name, runs in (("data", data), ("code", code)):
        for i, r in enumerate(runs):
            ran = {}
            for k, v in r.items():
                m = SCENE.search(k + "=" + v)
                if m and k.startswith("scene[" + m.group(1) + "]."):
                    ran.setdefault(m.group(1), set()).add(m.group(2))
            if not ran:
                diffs.append((loyalty, "plotscene[...]", "no scene report in %s world %d" % (name, i + 1), ""))
            for scene, hows in sorted(ran.items()):
                want = "data" if name == "data" and scene in listed else "code"
                if hows != {want}:
                    diffs.append((loyalty, "plotscene[%s]" % scene, "%s world %d: ran from %s" % (name, i + 1, ",".join(sorted(hows))),
                                  "expected " + want + (" (listed by plot data)" if scene in listed else "")))
                if name == "data" and "data" in hows:
                    from_data.add(scene)

    # Special missions: "plotmissiondata[SPECIALMISSION_*]=1" lines (bot "plot missions") in the data worlds.
    mlisted = {k[16:-1] for r in data for k in r if k.startswith("plotmissiondata[")}
    missions_all |= mlisted
    for name, runs in (("data", data), ("code", code)):
        for i, r in enumerate(runs):
            for k, v in r.items():
                m = MISSION.match(k)
                if not m:
                    continue
                mid = m.group(1)
                missions_built.add(mid)
                want = "data" if name == "data" and mid in mlisted else "code"
                if v != want:
                    diffs.append((loyalty, k, "%s world %d: built from %s" % (name, i + 1, v),
                                  "expected " + want + (" (listed by plot missions)" if mid in mlisted else "")))
                if name == "data" and v == "data":
                    missions_from_data.add(mid)

    # Which replies come from data: "plotreplydata[ARC]=1" lines (run-all) in the data worlds.
    rlisted = {k[14:-1] for r in data for k in r if k.startswith("plotreplydata[")}
    replies_all |= rlisted
    for name, runs in (("data", data), ("code", code)):
        for i, r in enumerate(runs):
            calls = 0
            for k, v in r.items():
                m = REPLY.search(k)
                if not m:
                    continue
                calls += 1
                want = "data" if name == "data" and m.group(1) in rlisted else "code"
                if name == "data":
                    reply_calls[v] = reply_calls.get(v, 0) + 1
                if v != want:
                    diffs.append((loyalty, k, "%s world %d: ran from %s" % (name, i + 1, v), "expected " + want))
            if "_mail" in loyalty and not calls:
                diffs.append((loyalty, "plotreply[...]", "no reply report in %s world %d" % (name, i + 1), ""))

    # Completion checks: "plotcompletedata[SPECIALMISSION_*]=1" lines (run-all) in the data worlds.
    clisted = {k[17:-1] for r in data for k in r if k.startswith("plotcompletedata[")}
    checks_all |= clisted
    for name, runs in (("data", data), ("code", code)):
        for i, r in enumerate(runs):
            for k, v in r.items():
                m = COMPLETE.search(k)
                if not m:
                    continue
                want = "data" if name == "data" and m.group(1) in clisted else "code"
                if name == "data":
                    check_calls[v] = check_calls.get(v, 0) + 1
                    if v == "data":
                        checks_from_data.add(m.group(1))
                if v != want:
                    diffs.append((loyalty, k, "%s world %d: ran from %s" % (name, i + 1, v), "expected " + want))

    def compared(k):
        return not k.startswith("plotdata[") and ".plotscene[" not in k and \
            not k.startswith("plotmissiondata[") and ".plotmission[" not in k and \
            not k.startswith("plotreplydata[") and not REPLY.search(k) and \
            not k.startswith("plotcompletedata[") and not COMPLETE.search(k)
    rdata, rcode = varying(data), varying(code)
    keys = {k for k in set().union(*data, *code) if compared(k)}
    nfixed = 0
    for k in sorted(keys):
        if k in rcode and k not in rdata and k in data[0]:
            warns.append((loyalty, k, data[0][k]))
        if k in rdata or k in rcode:
            # Random between seeds: the same seed should still give the same value in both builds.
            for i in range(3):
                dv, cv = data[i].get(k, "<missing>"), code[i].get(k, "<missing>")
                if dv != cv:
                    if strict:
                        diffs.append((loyalty, "%s (seed %d)" % (k, i + 1), cv, dv))
                    else:
                        lines.append((loyalty, k, i + 1))
                    break
            continue
        nfixed += 1
        dv, cv = data[0].get(k, "<missing>"), code[0].get(k, "<missing>")
        if dv != cv:
            diffs.append((loyalty, k, cv, dv))
    print(f"{loyalty}: compared {nfixed} fixed lines ({len(keys) - nfixed} random between seeds)")

with open(os.path.join(out, "diff.txt"), "w", encoding="latin-1") as f:
    for loyalty, k, cv, dv in diffs:
        f.write(f"[{loyalty}] {k}\n  code: {cv}\n  data: {dv}\n")
print(f"scenes in data (plot data): {len(listed_all)}" + (" (" + ", ".join(sorted(listed_all, key=lambda s: tuple(map(int, s.split("."))))) + ")" if listed_all else ""))
print(f"scenes that ran from data: {len(from_data)}")
print(f"special missions in data (plot missions): {len(missions_all)}" + (" (" + ", ".join(sorted(missions_all)) + ")" if missions_all else ""))
print(f"special missions built from data: {len(missions_from_data)}; built in any world: {len(missions_built)}")
for mid in sorted(missions_all - missions_from_data):
    diffs.append(("all", "plotmission[%s]" % mid, "never built in a data world", "add a run that builds it"))
print(f"replies in data: {len(replies_all)}" + (" (" + ", ".join(sorted(replies_all)) + ")" if replies_all else ""))
print(f"reply calls in the data worlds: {reply_calls.get('data', 0)} from data, {reply_calls.get('code', 0)} from code")
print(f"completion checks in data: {len(checks_all)}" + (" (" + ", ".join(sorted(checks_all)) + ")" if checks_all else ""))
print(f"completion check calls in the data worlds: {check_calls.get('data', 0)} from data, {check_calls.get('code', 0)} from code")
for cid in sorted(checks_all - checks_from_data):
    diffs.append(("all", "plotcomplete[%s]" % cid, "never ran in a data world", "add a mail that runs it"))
for loyalty, k, v in warns[:10]:
    print(f"warn [{loyalty}] {k}: random in code, the same in every data world: {v[:120]}")
if lines:
    print(f"warn {len(lines)} random lines differ between data and code for the same seed (strict mode fails on them), e.g.:")
    for loyalty, k, seed in lines[:5]:
        print(f"       [{loyalty}] seed {seed}: {k[:160]}")
for loyalty, k, cv, dv in diffs[:40]:
    print(f"FAIL [{loyalty}] {k}\n       code: {cv[:200]}\n       data: {dv[:200]}")
if len(diffs) > 40:
    print(f"... {len(diffs) - 40} more in {out}/diff.txt")
print("PLOT PARITY " + ("FAILED" if diffs else "PASSED"))
sys.exit(1 if diffs else 0)
PY
rc=$?
echo "plot parity took $(( $(date +%s) - start ))s"
exit $rc
