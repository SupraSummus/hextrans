#!/bin/sh
#
# This file is part of the Simutrans project under the Artistic License.
# (see LICENSE.txt)
#

#
# Mutation campaign of one in-process libFuzzer harness:
#
#   tools/fuzz_campaign.sh HARNESS SECONDS
#
# HARNESS names a directory under src/fuzz/corpus/
# (nettool, command_preauth, pak),
# fuzzed by build-fuzz/src/fuzz/fuzz_HARNESS.
# The run reads the committed seeds and grows fuzz-corpus/HARNESS;
# a crash, leak or sanitizer hit lands in fuzz-crashes/HARNESS/
# and makes the script fail.
# What becomes of either: documentation/fuzz-corpora.md.
#

set -eu

corpus=fuzz-corpus/$1
crashes=fuzz-crashes/$1
mkdir -p "$corpus" "$crashes"

# In fork mode libFuzzer adds an input to the first directory
# only when it brings a feature none of the directories had,
# so the corpus grows with coverage alone and needs no pruning.
UBSAN_OPTIONS=print_stacktrace=1 exec "build-fuzz/src/fuzz/fuzz_$1" \
	-fork="$(nproc)" -max_total_time="$2" -artifact_prefix="$crashes/" \
	"$corpus" "src/fuzz/corpus/$1"
