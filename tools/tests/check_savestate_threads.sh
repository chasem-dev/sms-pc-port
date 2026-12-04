#!/usr/bin/env bash
# Exercise save/load with real asynchronous THP decoding and rendering.
# Run from the game/repository directory, with its assets available:
#   SMS_HD_CUTSCENES=/path/to/pack bash tools/tests/check_savestate_threads.sh /path/to/sms /path/to/GMSE01.iso
# Uses private saves and caches; no existing memory card or state is changed.
set -euo pipefail
exe=$1
disc=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
limit=$(command -v timeout || command -v gtimeout || true)
status=0
SMS_SETTINGS=/dev/null SMS_BINDINGS=/dev/null SMS_TEXTURE_PACKS=0 \
SMS_SAVE_DIR="$work/card" SMS_SAVE_STATE_DIR="$work/states" XDG_CACHE_HOME="$work/cache" \
SMS_HEADLESS=1 SMS_GX_BACKEND=opengl SMS_GX_SCALE=1 SMS_AUDIO=0 \
SMS_SKIP_MOVIES=1 SMS_VI_DETERMINISTIC=0 SMS_FIELD_CLOCK=retrace SMS_FRAME_RATE=60 \
SMS_WARP=1,8,1 SMS_TRACE_SYNC=+0 SMS_TRACE_FRAMES=8500 \
SMS_AUTOPRESS='START@1400,STICK_LEFT@2000,A@2400,STICK_LEFT@3100,A@3250,A@3450,A@3800,SAVE_STATE@5200,LOAD_STATE@5800,LOAD_STATE@6100,LOAD_STATE@6400,LOAD_STATE@6700,LOAD_STATE@7000,LOAD_STATE@7300,LOAD_STATE@7600,LOAD_STATE@7900,LOAD_STATE@8200' \
  ${limit:+$limit 180} "$exe" "$disc" > "$work/game.log" 2>&1 || status=$?
exact=$(grep -c '\[savestate\] loaded .* exactly$' "$work/game.log" || true)
if [[ "$status" != 0 || "$exact" != 9 ]] \
  || grep -q 'loading the position only\|State loaded (position only)' "$work/game.log"; then
  cat "$work/game.log"
  echo "FAIL: exit $status, $exact of 9 exact restores"
  exit 1
fi
grep '\[savestate\]' "$work/game.log"
echo 'PASS: all 9 asynchronous restores were exact'
