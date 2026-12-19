#!/bin/bash
#
# Runs the construction order fuzzer (tools/order_fuzz/scenario.nut) and
# prints the raw results; pipe them into analyse.py.
#
# usage: tools/order_fuzz/run.sh [pakdir] [simutrans binary]
#   pakdir   pakset directory under simutrans/, default "pak"
#   binary   default build/simutrans/simutrans
#
# ORDERFUZZ_LOG=<dir> keeps the game logs there (one per attempt).
#
# The engine's user directory is a temporary one, so nothing in ~/simutrans is
# touched.  The game never exits by itself; it is stopped once the scenario
# prints "ORDERFUZZ DONE".  If it crashes, the case it was running is reported
# as CRASH, added to the skip list, and the game is started again from the
# prefix that case belongs to.
#
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
PAK=${1:-pak}
SIM=$(realpath "${2:-$ROOT/build/simutrans/simutrans}")

USERDIR=$(mktemp -d)
trap 'rm -rf "$USERDIR"' EXIT
SCEN="$USERDIR/simutrans/addons/$PAK/scenario/order-fuzz"
mkdir -p "$SCEN"
ln -s "$ROOT/tools/order_fuzz/scenario.nut" "$SCEN/scenario.nut"
ln -s "$ROOT/tests/empty-16x16.sve" "$SCEN/empty-16x16.sve"
printf 'frames_per_second = 100\nfast_forward_frames_per_second = 100\n' > "$USERDIR/simutrans/simuconf.tab"

LOGDIR=${ORDERFUZZ_LOG:-$USERDIR}
mkdir -p "$LOGDIR"

first_prefix=0
crashed=""
resume_after=null
attempt=0
cd "$ROOT/simutrans"
while :; do
	attempt=$((attempt + 1))
	printf 'first_prefix <- %d\ncrashed <- {%s}\nresume_after <- %s\n' "$first_prefix" "$crashed" "$resume_after" > "$SCEN/config.nut"
	LOG="$LOGDIR/attempt$attempt.log"
	# -until puts the game in fast forward, which steps the world (and so
	# resumes the script) far more often
	XDG_DATA_HOME="$USERDIR" "$SIM" -use_workdir -objects "$PAK" -lang en -scenario order-fuzz -addons \
		-debug 2 -until 9999.1 > "$LOG" 2>&1 &
	pid=$!
	while kill -0 $pid 2>/dev/null; do
		sleep 1
		if grep -aq 'ORDERFUZZ DONE\|ORDERFUZZ ERROR' "$LOG"; then
			kill $pid
			break
		fi
	done
	wait $pid 2>/dev/null

	grep -a 'ORDERFUZZ' "$LOG" | sed 's/.*ORDERFUZZ /ORDERFUZZ /' | grep -v '^ORDERFUZZ RUN '
	echo "ORDERFUZZ ATTEMPT $attempt" >&2
	if grep -aq 'ORDERFUZZ DONE\|ORDERFUZZ ERROR' "$LOG"; then
		break
	fi
	last=$(grep -a 'ORDERFUZZ RUN ' "$LOG" | tail -n 1 | sed 's/.*ORDERFUZZ RUN //')
	prefix=$(grep -a 'ORDERFUZZ PREFIX-START ' "$LOG" | tail -n 1 | sed 's/.*PREFIX-START \([0-9]*\).*/\1/')
	if [[ -z "$last" || -z "$prefix" ]]; then
		echo "game stopped before the fuzzer started; last log lines:" >&2
		tail -n 30 "$LOG" >&2
		exit 1
	fi
	echo "ORDERFUZZ CRASH $last :: $(grep -a -m1 'ERROR: AddressSanitizer\|runtime error\|malloc\|FATAL\|Segmentation\|Assertion' "$LOG" | head -c 300)"
	crashed="$crashed [\"$last\"]=1,"
	resume_after="\"$last\""
	first_prefix=$prefix
done
