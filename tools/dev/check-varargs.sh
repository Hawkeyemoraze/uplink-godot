#!/usr/bin/env bash
# ReImagined (UTF-8 strings phase, docs/reimagined/TEXT.md): find class objects passed through "..." (printf and
# friends). An RiString or std::string there compiles under GCC (the game builds with -w) but is undefined: garbage
# on Linux, a crash on Windows. Clang refuses it (-Wnon-pod-varargs), so this runs a clang syntax-only pass over
# the game sources, with the same flags as the real build.
#
#   tools/dev/check-varargs.sh [build-dir]      # default build/linux (configure it first: cmake --preset linux)
#
# Needs clang++ and ninja. Exit 0 clean, 1 findings, 2 setup problem. About 15 s on 4 cores.
set -uo pipefail
cd "$(git rev-parse --show-toplevel)" || exit 2
BUILD=${1:-build/linux}
command -v clang++ >/dev/null || { echo "check-varargs: clang++ not found"; exit 2; }
[ -f "$BUILD/build.ninja" ] || { echo "check-varargs: $BUILD is not a configured ninja build"; exit 2; }

tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
ninja -C "$BUILD" -t commands 2>/dev/null | grep -E -- ' -c [^ ]*/uplink/src/[^ ]*\.cpp' | sort -u \
    | sed -E -e 's#^(ccache )?[^ ]*(c\+\+|g\+\+)[^ ]* #clang++ #' \
             -e 's/ -f(no-)?permissive//g' -e 's/ -w / /' \
             -e 's/ -MD -MT [^ ]* -MF [^ ]*//' -e 's/ -o [^ ]*\.o / -fsyntax-only /' \
             -e 's/$/ -Wno-everything -Werror=non-pod-varargs/' > "$tmp/cmds"
n=$(wc -l < "$tmp/cmds")
[ "$n" -gt 0 ] || { echo "check-varargs: no game compile commands found in $BUILD"; exit 2; }
# The same source can be in two targets (exe and uplink_core): check each file once.
awk '{ for (i = 1; i <= NF; i++) if ($i == "-c") f = $(i + 1); if (!(f in seen)) { seen[f] = 1; print } }' "$tmp/cmds" > "$tmp/once"
xargs -P "$(nproc)" -I{} sh -c '{} 2>&1' < "$tmp/once" > "$tmp/log" 2>&1
errs=$(grep -E 'error: ' "$tmp/log")
if echo "$errs" | grep -q 'non-pod-varargs\|non-trivial object'; then
    echo "== class object passed through '...': call .c_str () (or pass a const char *)"
    grep -E -A3 'non-pod-varargs' "$tmp/log" | head -60
    exit 1
fi
if [ -n "$errs" ]; then
    echo "check-varargs: clang could not parse some files (not a varargs finding):"
    echo "$errs" | head -20
    exit 2
fi
echo "check-varargs: clean ($(wc -l < "$tmp/once") files)"
