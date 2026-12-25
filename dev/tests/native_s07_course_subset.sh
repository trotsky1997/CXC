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
  printf 'S07 selected %s (%s original fixtures): %s\n' "$pa" "$#" "$cases"
  (cd "$pa"; scripts/run_all_tests.pl "$compiler" my "$cases"; scripts/compare_results.pl ref my "$cases")
}
run_pa pa16 \
 tests/general/100-constexpr-local-and-if.t \
 tests/general/100-constexpr-for-loop.t \
 tests/general/100-constexpr-while-loop.t \
 tests/general/100-constexpr-recursive-call.t \
 tests/general/100-constexpr-recursive-depth.t \
 tests/general/500-bad-constexpr-scalar-runtime-initializer.t \
 tests/general/500-constexpr-executed-declaration-runtime-init-bad.t
run_pa pa19 tests/spec/100-constexpr-integral-template-argument.t
