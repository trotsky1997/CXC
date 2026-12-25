-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRUnsignedRange
import Lean
open Lean Elab Command
run_cmd do
  for decl in #[``Strict.LowIRUnsignedRange.subtraction_order,
    ``Strict.LowIRUnsignedRange.endpoints_sound,
    ``Strict.LowIRUnsignedRange.high_no_wrap,
    ``Strict.LowIRUnsignedRange.accepted_result] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited four LowIR unsigned range theorems"
