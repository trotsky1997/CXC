-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRScaledCounter
import Lean
open Lean Elab Command
run_cmd do
  for decl in #[``Strict.LowIRScaledCounter.step_sound,
    ``Strict.LowIRScaledCounter.recurrence_sound,
    ``Strict.LowIRScaledCounter.shared_step] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited three LowIR scaled counter value theorems"
