-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRMask
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.LowIRMask.keep_mask, ``Strict.LowIRMask.clear_mask] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited two LowIR mask value theorems"
