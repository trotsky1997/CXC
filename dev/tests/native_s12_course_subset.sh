#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
[[ $# == 2 ]] || { echo "usage: $0 abimangle cppgm" >&2; exit 2; }
abi=$(realpath "$1"); cppgm=$(realpath "$2")
cd "$(dirname "$0")/../.."
export CPPGM_BATCH_TESTS=1 CPPGM_HOST_CXX=g++ CPPGM_HOST_CC=gcc
run_pa(){
 local pa=$1 tool=$2; shift 2
 printf 'S12 original %s (%s): %s\n' "$pa" "$#" "$*"
 (cd "$pa";scripts/run_all_tests.pl "$tool" my "$*";scripts/compare_results.pl ref my "$*")
}
run_pa pa9 "$abi" tests/abi/100-zero-parameter-function-type.t tests/abi/100-pointer-to-const-int.t tests/abi/100-c-linkage-function.t tests/abi/300-canonical-cv-type-substitution.t tests/abi/200-abi-tagged-special-types.t tests/abi/300-function-template-prefix-result.t tests/abi/300-function-template-substitution-index.t tests/abi/200-covariant-thunk.t
run_pa pa25 "$cppgm" tests/general/100-extern-c-two-source-call.t tests/general/100-two-source-call.t tests/general/100-scoped-enum-parameter-defined-in-separate-object.t tests/general/200-runtime-stack-arg-array-decay-with-double.t
# Original PA27/28 interoperability harnesses compile their separately
# supplied reference partner using the host toolchain and perform their
# specified host link. The primary object is always actual Native cppgm;
# these are isolated ABI reference checks, not a product backend fallback.
run_pa pa27 "$cppgm" tests/general/100-extern-c-object.t tests/general/200-host-c-linkage-namespace-function-symbol-spelling.t tests/general/200-host-top-level-cv-parameter-symbol-spelling.t tests/general/200-host-f64-call-arg-shuffle.t tests/general/200-host-large-class-by-value-memory-argument.t
run_pa pa28 "$cppgm" tests/general/200-host-abi-tag-on-enum-mangling-host-u1.t tests/general/200-host-abi-tag-on-enum-mangling-host-u2.t tests/general/200-host-memfnptr-arg-on-stack-abi-host-u1.t tests/general/200-host-memfnptr-arg-on-stack-abi-host-u2.t
