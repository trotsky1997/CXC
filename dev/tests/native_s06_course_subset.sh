#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
if [[ $# != 1 ]]; then echo "usage: $0 /absolute/path/to/cppgm" >&2; exit 2; fi
compiler=$(realpath "$1")
cd "$(dirname "$0")/../.."
export CPPGM_APP_ARGS='--emit-lowir -O0'
export CPPGM_BATCH_TESTS=1
run_pa() {
  local pa=$1; shift
  local cases="$*"
  printf 'S06 selected %s (%s original fixtures): %s\n' "$pa" "$#" "$cases"
  (cd "$pa"; scripts/run_all_tests.pl "$compiler" my "$cases"; scripts/compare_results.pl ref my "$cases")
}
run_pa pa14 \
 tests/general/100-cxx20-concept-reference.t \
 tests/general/100-cxx20-concept-arity-bad.t \
 tests/general/100-cxx20-concept-nonbool-bad.t
run_pa pa15 \
 tests/general/100-cxx20-concept-normalization-dag.t \
 tests/general/100-cxx20-concept-short-circuit.t \
 tests/spec/300-function-explicit-specialization-simple.t
run_pa pa17 \
 tests/spec/100-partial-specialization-cv-pointer-selection.t \
 tests/spec/100-nested-cv-pointer-partial-specialization-ordering.t
run_pa pa18 tests/general/300-explicit-specialization-selects-concrete-primary.t
run_pa pa19 \
 tests/spec/200-function-explicit-specialization-deduced.t \
 tests/spec/100-pointer-cv-partial-specialization-conflict.t
