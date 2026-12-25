-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRNarrow
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.LowIRNarrow.trunc_sub, ``Strict.LowIRNarrow.trunc_commutes,
                ``Strict.LowIRNarrow.substitute_low_operands, ``Strict.LowIRNarrow.zero_extended_operands] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited four LowIR narrowing value theorems"
