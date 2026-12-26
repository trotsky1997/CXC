#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
[[ $# == 3 ]] || { echo "usage: $0 cppgm lowir lowir2native" >&2;exit 2; }
cppgm=$(realpath "$1"); lowir=$(realpath "$2"); native=$(realpath "$3")
cd "$(dirname "$0")/../.."
export CPPGM_BATCH_TESTS=1
pa24='tests/strict/100-ret0.t tests/strict/100-immediate-move-encoding-boundaries.t tests/strict/100-fallthrough-jump-encoding.t tests/strict/100-direct-call-branch.t tests/strict/200-pcrel-global-data-load.t tests/strict/300-unsigned-compare-predicates.t tests/strict/200-bad-missing-terminator.t'
printf 'S11 PA24 actual Native original cases: %s\n' "$pa24"
(cd pa24;scripts/run_all_tests.pl "$native" my "$pa24";scripts/compare_results.pl ref my "$pa24")
pa29='tests/spec/200-module-standalone.t tests/spec/200-assembly-function-standalone.t tests/source/100-gnu-asm-keyword-statement.t tests/source/100-gnu-asm-output-operand-statement.t tests/source/200-module-x86-jump-layout.t tests/reject/100-setcc-wide.t tests/reject/100-undefined-local-branch.t tests/reject/100-immediate-domain-boundary.t'
printf 'S11 PA29 actual integrated assembler original cases: %s\n' "$pa29"
make -C pa29 test-nobuild CPPGM_TEST_APP="$cppgm" LOWIR_APP="$lowir" LOWIR2NATIVE_APP="$native" CPPGM_ASSEMBLY_LEVELS=O0 TEST="$pa29"
