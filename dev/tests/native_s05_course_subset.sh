#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# S05 exact original course subset, procedural template entity/deduction.
set -euo pipefail
if [[ $# != 1 ]]; then echo "usage: $0 /absolute/path/to/cppgm" >&2; exit 2; fi
compiler=$(realpath "$1")
cd "$(dirname "$0")/../.."
export CPPGM_APP_ARGS='--emit-lowir -O0'
export CPPGM_BATCH_TESTS=1
run_pa() {
  local pa=$1; shift
  local cases="$*"
  printf 'S05 selected %s (%s original fixtures): %s\n' "$pa" "$#" "$cases"
  (cd "$pa"; scripts/run_all_tests.pl "$compiler" my "$cases"; scripts/compare_results.pl ref my "$cases")
}
run_pa pa14 \
  tests/general/100-function-template-explicit.t \
  tests/general/100-namespace-template-function.t \
  tests/general/100-function-template-definition-before-redeclaration.t \
  tests/general/100-partial-explicit-function-template-id-call.t \
  tests/general/100-qualified-namespace-function-template-definition.t \
  tests/general/100-function-template-name-without-target-crash-bad.t \
  tests/general/100-local-alias-shadows-template-parameter-bad.t \
  tests/spec/100-typedef-template-argument-witness-normalization.t
run_pa pa15 \
  tests/spec/100-integral-function-nontype-parameter.t \
  tests/general/100-non-type-function-template.t \
  tests/general/100-nontype-template-parameter-default.t
run_pa pa17 tests/general/300-function-template-redeclaration-equivalent-alias-entity.t
run_pa pa18 \
  tests/general/100-function-template-deduction.t \
  tests/general/100-bad-function-template-deduction-cv-mismatch-call.t
