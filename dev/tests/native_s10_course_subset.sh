#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
cppgm=$(realpath "$1")
cd "$(dirname "$0")/../.."
export CPPGM_BATCH_TESTS=1 CPPGM_APP_ARGS='--emit-lowir -O0'
run_pa(){
 local pa=$1;shift
 printf 'S10 selected %s (%s original fixtures): %s\n' "$pa" "$#" "$*"
 (cd "$pa";scripts/run_all_tests.pl "$cppgm" my "$*";scripts/compare_results.pl ref my "$*")
}
run_pa pa11 tests/general/100-empty-class-sizeof.t tests/general/100-class-local-sizeof.t tests/general/100-class-size-overflow-bad.t tests/general/200-constructor-member-init.t tests/general/100-destructor-explicit-return-subobjects.t tests/general/100-deleted-constructor-selected-bad.t
run_pa pa12 tests/general/100-user-copy-constructor.t tests/general/300-refmember-copy-constructor-binds-storage.t tests/general/300-defaulted-copy-constructor-base-copy-init.t tests/general/400-empty-member-copy.t
run_pa pa13 tests/general/300-virtual-override-most-derived-match.t tests/general/400-readonly-vtables-and-rtti.t tests/general/100-virtual-constructor-bad.t
run_pa pa20 tests/general/100-constructor-braced-init-expression.t tests/general/200-local-aggregate-array-copy-and-braces.t
run_pa pa21 tests/general/200-aggregate-nontrivial-members-use-constructors.t tests/general/300-rtti-evaluated-call-demand.t
run_pa pa22 tests/general/100-dynamic-cast-void.t tests/general/100-multiple-inheritance-copy.t
run_pa pa23 tests/general/100-virtual-base-by-value-slicing.t tests/general/100-shared-virtual-exception-wide-bad.t
