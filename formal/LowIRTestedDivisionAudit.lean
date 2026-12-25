-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRTestedDivision
import Lean
open Lean Elab Command
run_cmd do
  for decl in #[``Strict.LowIRTestedDivision.divide_nonnegative,
    ``Strict.LowIRTestedDivision.remainder_nonnegative] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited two LowIR tested division value theorems"
