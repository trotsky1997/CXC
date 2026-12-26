#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
[[ $# == 1 ]] || { echo "usage: $0 cppgm" >&2; exit 2; }
cppgm=$(realpath "$1")
cd "$(dirname "$0")/../../pa25"
export CPPGM_BATCH_TESTS=1
cases="tests/general/100-constant-linkage-across-tus.t tests/general/100-extern-c-two-source-call.t tests/general/100-function-redeclaration-linkage-cross-tu.t tests/general/100-local-class-members-vague-linkage.t tests/general/100-two-source-call.t tests/general/300-key-function-vtable-object-link.t tests/general/300-multiple-explicit-function-specializations-separate-object.t"
scripts/run_all_tests.pl "$cppgm" my "$cases"
scripts/compare_results.pl ref my "$cases"
