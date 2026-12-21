-- SPDX-License-Identifier: Apache-2.0
import Division
import Lean

open Lean Elab Command
run_cmd do
  let proofs := #[``Division.sweep_exact, ``Division.align, ``Division.general_exact,
    ``Division.append_exact, ``Division.digits_exact, ``Division.power_exact,
    ``Division.unsigned_exact, ``Division.magnitude_exact, ``Division.sign_exact,
    ``Division.signed_values, ``Division.representable, ``Division.signed_exact,
    ``Division.old_count, ``Division.binary_guard, ``Division.gap_bound,
    ``Division.saves_iterations, ``Division.cost_cap, ``Division.no_extra_work,
    ``Division.chunk_counterexample, ``Division.repaired, ``Division.sign_counterexample,
    ``Division.extremes]
  for p in proofs do
    for d in ← collectAxioms p do
      unless #[``propext, ``Quot.sound].contains d do
        throwError "unexpected proof dependency {d} in {p}"
  IO.println s!"Audited {proofs.size} division theorems"
