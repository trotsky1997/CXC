#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
if [[ $# != 2 ]]; then echo "usage: $0 /absolute/path/to/cppgm /absolute/path/to/lowir" >&2; exit 2; fi
cppgm=$(realpath "$1")
lowir=$(realpath "$2")
cd "$(dirname "$0")/../.."
export CPPGM_BATCH_TESTS=1
run_pa() {
 local pa=$1 tool=$2; shift 2
 local listed="$*"
 printf 'S09 selected %s (%s original fixtures): %s\n' "$pa" "$#" "$listed"
 (cd "$pa"; scripts/run_all_tests.pl "$tool" my "$listed"; scripts/compare_results.pl ref my "$listed")
}
unset CPPGM_APP_ARGS
run_pa pa8 "$lowir" tests/spec/100-ret0.t tests/spec/100-if-else.t \
 tests/spec/100-phi-control-flow.t tests/spec/100-bad-phi-missing-predecessor.t \
 tests/spec/100-bad-phi-placement.t tests/spec/100-bad-phi-type.t \
 tests/spec/100-bad-missing-terminator.t tests/spec/100-local-arith.t tests/spec/100-simple-call.t
export CPPGM_APP_ARGS='--emit-lowir -O0'
run_pa pa10 "$cppgm" tests/general/100-if-else.t tests/general/100-for-loop.t \
 tests/general/100-do-while-lowering.t tests/general/100-while-break.t \
 tests/general/100-continue-inside-switch-targets-loop.t tests/general/200-direct-short-circuit-condition-branch.t \
 tests/general/300-defined-nonvoid-control-flow.t tests/general/100-goto-bypasses-initialization-bad.t
