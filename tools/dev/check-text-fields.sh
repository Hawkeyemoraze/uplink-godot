#!/usr/bin/env bash
# ReImagined (UTF-8 strings phase, docs/reimagined/TEXT.md): find sizeof() taken of an RiString field.
#
#   tools/dev/check-text-fields.sh
#
# A char [N] field that became an RiString still compiles inside sizeof(), but sizeof is now the size of the
# object (about 32 bytes), not of the text: UplinkStrncpy ( buf, c->ip, sizeof ( c->ip ) ) would overrun a
# smaller buf. Checks the whole tree (not only added lines), because the risky lines are old ones nobody touched.
# Flags sizeof ( x.f ), sizeof ( x->f ) anywhere and sizeof ( f ) in the class's own .cpp, for every field f
# declared as RiString in a header. A line that is really fine can carry `// text-ok: <reason>`.
# Exit 0 clean, 1 findings.
set -uo pipefail
cd "$(git rev-parse --show-toplevel)" || exit 2

SRC=uplink/src
found=0
# "<header>\t<field>" for every RiString field
fields=$(grep -rnE --include='*.h' '^\s*RiString\s+[A-Za-z_]\w*\s*;' "$SRC" | perl -ne 'm{^([^:]+):\d+:\s*RiString\s+(\w+)} and print "$1\t$2\n"')
[ -z "$fields" ] && { echo "check-text-fields: no RiString fields yet"; exit 0; }

names=$(echo "$fields" | cut -f2 | sort -u | paste -sd'|')
# 1. member access anywhere
hits=$(grep -rnE --include='*.cpp' --include='*.h' "sizeof\s*\(?\s*([A-Za-z_][\w\[\]\(\) ]*(\.|->)\s*)+($names)\s*\)?" "$SRC" | grep -v 'text-ok' \
       | N="$names" perl -ne 'BEGIN { %n = map { $_ => 1 } split /\|/, $ENV{N} }
                   while (/sizeof\s*\(?\s*(?:[\w\[\]\(\) ]*(?:\.|->)\s*)+(\w+)\s*\)?/g) { if ($n{$1}) { print; last } }')
# 2. bare name inside the class's own .cpp
while IFS=$'\t' read -r header field; do
    cpp="${header%.h}.cpp"
    [ -f "$cpp" ] || continue
    h=$(grep -nE "sizeof\s*\(?\s*$field\s*\)?([^A-Za-z0-9_]|$)" "$cpp" | grep -v 'text-ok' | sed "s|^|$cpp:|")
    [ -n "$h" ] && hits="$hits"$'\n'"$h"
done <<< "$fields"

hits=$(echo "$hits" | sed '/^\s*$/d' | sort -u)
if [ -n "$hits" ]; then
    echo "== sizeof of an RiString field (the object's size, not the text's): use .size () or a named SIZE_ constant"
    echo "$hits" | cut -c1-200
    exit 1
fi
echo "check-text-fields: clean ($(echo "$fields" | wc -l) RiString fields)"
