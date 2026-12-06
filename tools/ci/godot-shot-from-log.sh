#!/usr/bin/env bash
# Recovers the Godot desktop screenshot that tools/ci/godot-linux.sh prints into the CI log.
#   tools/ci/godot-shot-from-log.sh <job id> [out.png] [owner/repo]
set -euo pipefail
JOB=$1; OUT=${2:-desktop.png}; REPO=${3:-Hawkeyemoraze/uplink-godot}
gh api "repos/$REPO/actions/jobs/$JOB/logs" \
  | sed 's/^[0-9T:.-]*Z //' \
  | sed -n '/^GODOT_SCREENSHOT_BEGIN$/,/^GODOT_SCREENSHOT_END$/p' \
  | sed '1d;$d' | base64 -d > "$OUT"
echo "wrote $OUT ($(wc -c < "$OUT") bytes)"
