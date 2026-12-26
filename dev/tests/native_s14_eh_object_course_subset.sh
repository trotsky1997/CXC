#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Original PA26 Native object/LSDA/relocation metadata reference cases.
set -euo pipefail
[[ $# == 1 ]] || exit 2
cppgm=$(realpath "$1")
cd "$(dirname "$0")/../../pa26"
export CPPGM_BATCH_TESTS=1
cases="tests/general/100-host-eh-runtime-declaration-reuse.t tests/general/100-host-eh-runtime-relocation-facts.t tests/general/100-host-eh-typeinfo-lsda-facts.t tests/general/100-host-eh-text-lowir-object.t tests/general/100-host-eh-shared-indirections.t tests/general/200-host-eh-cleanup-only-resume-facts.t"
scripts/run_all_tests.pl "$cppgm" my "$cases"
scripts/compare_results.pl ref my "$cases"
