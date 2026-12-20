#!/bin/sh
#
# This file is part of the Simutrans project under the Artistic License.
# (see LICENSE.txt)
#

#
# Builds one fuzz harness with AFL++ and runs it:
#
#   tools/fuzz.sh replay HARNESS             each seed and committed input once
#   tools/fuzz.sh campaign HARNESS SECONDS   mutation, growing fuzz-corpus/HARNESS
#   tools/fuzz.sh minimize HARNESS IN OUT    the fewest bytes of IN that still crash
#
# HARNESS names src/fuzz/fuzz_HARNESS.cc.
# Every mode runs one input per process,
# forked after the harness has stood up,
# so an input does the same in a replay, a campaign and a minimization.
# A replay or a campaign fails on a crash, a sanitizer hit
# or, in a harness that does not stand up the engine, a leak;
# a campaign leaves the input in fuzz-crashes/HARNESS/.
# What the corpora hold and what a finding becomes:
# documentation/fuzz-corpora.md.
#

set -eu

usage() {
	echo "usage: $0 replay HARNESS | campaign HARNESS SECONDS | minimize HARNESS IN OUT" >&2
	exit 2
}

[ $# -ge 2 ] || usage
mode=$1
harness=$2
shift 2
corpus=src/fuzz/corpus

# What a harness says here is where its committed inputs are,
# what writes its seeds
# and whether it stands up the engine on pak64 (fuzz_engine.h).
case $harness in
	nettool|command_preauth)
		engine=no
		inputs=$corpus/$harness
		seeder=gen_smoke_seeds ;;
	pak)
		engine=no
		inputs=$corpus/pak
		seeder=none ;;
	rotation)
		engine=yes
		inputs=$corpus/rotation
		seeder=harness ;;
	command)
		# the reproducers of fuzz_rotation decode the same way here
		engine=yes
		inputs="$corpus/command $corpus/rotation"
		seeder=harness ;;
	savegame)
		engine=yes
		inputs="$corpus/savegame tests/*.sve"
		seeder=none ;;
	*)
		usage ;;
esac

# absolute, as a harness that stands up the engine changes directory
root=$PWD
bin=$root/build-fuzz/src/fuzz/fuzz_$harness
# written afresh from their source in each run, never committed
seeds=build-fuzz/seeds/$harness

export AFL_FUZZER_LOOPCOUNT=1
export UBSAN_OPTIONS=print_stacktrace=1:abort_on_error=1
if [ $engine = yes ]; then
	# the engine leaves allocations behind (documentation/fuzz-corpora.md)
	export ASAN_OPTIONS=print_stacktrace=1:abort_on_error=1:detect_leaks=0
	export SIMUTRANS_FUZZ_BASE="$root/simutrans"
	if [ ! -d simutrans/pak ]; then
		(cd simutrans && ../tools/get_pak.sh pak64)
	fi
else
	export ASAN_OPTIONS=print_stacktrace=1:abort_on_error=1:detect_leaks=1
fi


# The sanitizers of the project's own builds,
# less the signed overflow check:
# an input picks every number,
# and sums such as the finance history totals overflow without touching memory.
build() {
	nooverflow=-fno-sanitize=signed-integer-overflow
	cmake -S . -B build-fuzz -DCMAKE_BUILD_TYPE=Debug \
		-DSIMUTRANS_BUILD_FUZZERS=ON -DSIMUTRANS_BACKEND=none \
		-DCMAKE_C_COMPILER=afl-clang-fast -DCMAKE_CXX_COMPILER=afl-clang-fast++ \
		-DSIMUTRANS_SANITIZE_ADDRESS=ON -DSIMUTRANS_SANITIZE_UNDEFINED=ON \
		-DCMAKE_C_FLAGS=$nooverflow -DCMAKE_CXX_FLAGS=$nooverflow > /dev/null
	cmake --build build-fuzz --target svnheader
	cmake --build build-fuzz --target "fuzz_$harness" -j "$(nproc)"
}

# afl-cmin and afl-tmin, unlike afl-fuzz, are told the size of the coverage map,
# and hand the harness its input only in a file (@@), not on stdin.
afl_tool() {
	tool=$1
	shift
	AFL_MAP_SIZE=8388608 "$tool" "$@" -m none -t 2000 -- "$bin" @@
}

write_seeds() {
	rm -rf "$seeds"
	mkdir -p "$seeds"
	case $seeder in
		gen_smoke_seeds)
			python3 src/fuzz/gen_smoke_seeds.py "$harness" "$seeds" ;;
		harness)
			SIMUTRANS_FUZZ_SEEDS="$root/$seeds" "$bin" > /dev/null ;;
	esac
}

# the seeds and the committed inputs, one path a line
seed_files() {
	for s in "$seeds" $inputs; do
		if [ -d "$s" ]; then
			find "$s" -type f | sort
		elif [ -f "$s" ]; then
			echo "$s"
		fi
	done
}


replay() {
	[ $# -eq 0 ] || usage
	build
	write_seeds
	seed_files | while read -r f; do
		echo "replay $f"
		"$bin" "$root/$f"
	done
}


# a finding is an input the campaign left in fuzz-crashes/
summary() {
	after=$(find "$corpus_out" -type f | wc -l)
	findings=$(($(find "$crashes" -type f | wc -l) - crashes_before))
	echo "fuzz.sh: $harness: corpus $before -> $after inputs, $findings findings"
}


campaign() {
	[ $# -eq 1 ] || usage
	corpus_out="$root/fuzz-corpus/$harness"
	crashes="$root/fuzz-crashes/$harness"
	mkdir -p "$corpus_out" "$crashes"
	before=$(find "$corpus_out" -type f | wc -l)
	crashes_before=$(find "$crashes" -type f | wc -l)
	trap summary EXIT
	build
	write_seeds

	work=$(mktemp -d)
	mkdir "$work/in" "$work/new"
	# a save is gzipped, and mutated gzip rarely gets past the decompressor
	n=0
	{ seed_files; find "$corpus_out" -type f; } | while read -r f; do
		n=$((n + 1))
		zcat -f "$f" > "$work/in/$n"
	done

	export AFL_NO_UI=1 AFL_SKIP_CPUFREQ=1 AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1
	export ASAN_OPTIONS="$ASAN_OPTIONS:symbolize=0"
	# One main instance and a secondary on each other core.
	# A child that runs past the timeout is no finding.
	i=1
	while [ $i -lt "$(nproc)" ]; do
		afl-fuzz -S "s$i" -i "$work/in" -o "$work/out" -m none -t 2000 -V "$1" -- "$bin" > /dev/null 2>&1 &
		i=$((i + 1))
	done
	afl-fuzz -M main -i "$work/in" -o "$work/out" -m none -t 2000 -V "$1" -- "$bin"
	wait

	for f in "$work"/out/*/crashes/id:*; do
		if [ -f "$f" ]; then
			cp "$f" "$crashes/crash-$(sha1sum < "$f" | cut -c1-40)"
		fi
	done
	# Each instance queues what is new to it, after the inputs it was given (orig:),
	# so the corpus is cut back to the fewest inputs that keep the coverage
	# of the old corpus and the queues.
	for f in "$corpus_out"/* "$work"/out/*/queue/id:*; do
		case $f in
			*orig:*) ;;
			*) if [ -f "$f" ]; then
				cp "$f" "$work/new/$(sha1sum < "$f" | cut -c1-40)"
			fi ;;
		esac
	done
	if [ -n "$(ls -A "$work/new")" ]; then
		afl_tool afl-cmin -i "$work/new" -o "$work/min"
		find "$corpus_out" -type f -delete
		cp "$work"/min/* "$corpus_out/"
	fi
	rm -rf "$work"
	[ "$(find "$crashes" -type f | wc -l)" = "$crashes_before" ]
}


# Any crash counts, so OUT may crash elsewhere than IN:
# its stack says.
minimize() {
	[ $# -eq 2 ] || usage
	build
	afl_tool afl-tmin -i "$1" -o "$2"
}


case $mode in
	replay|campaign|minimize)
		"$mode" "$@" ;;
	*)
		usage ;;
esac
