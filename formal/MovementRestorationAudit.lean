-- SPDX-License-Identifier: Apache-2.0
import Strict.MovementRestoration
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.Movement.restore_both_candidates, ``Strict.Movement.restore_first_not_enough] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited two movement restoration theorems"
