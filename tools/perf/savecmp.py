#!/usr/bin/env python3
# ReImagined: compare two plain saves from the perf mode (tools/perf/run-perf.sh).
# HUBS.state is skipped: its upkeep runs on a real-time clock, so it differs run to run.
#   python3 tools/perf/savecmp.py a.sav b.sav
import sys, struct
def strip(b, names=(b'HUBS.state',)):
    for n in names:
        i = b.find(n)
        if i < 0: continue
        j = i + len(n)
        ver, ln = struct.unpack('<ii', b[j:j+8])
        b = b[:i] + b[j+8+ln:]
    return b
a = strip(open(sys.argv[1],'rb').read()); b = strip(open(sys.argv[2],'rb').read())
if a == b: print('IDENTICAL (excluding HUBS.state)', len(a)); sys.exit(0)
n = min(len(a), len(b)); first = next((i for i in range(n) if a[i]!=b[i]), n)
print('DIFFER', len(a), len(b), 'first at', first); print(a[first-120:first+80]); print(b[first-120:first+80]); sys.exit(1)
