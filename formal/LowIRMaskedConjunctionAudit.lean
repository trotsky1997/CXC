-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRMaskedConjunction
import Lean
open Lean Elab Command
run_cmd do
  for decl in #[``Strict.LowIRMaskedConjunction.merge_eq, ``Strict.LowIRMaskedConjunction.merge_ne] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited two masked conjunction value theorems"
