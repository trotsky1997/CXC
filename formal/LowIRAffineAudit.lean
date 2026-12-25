-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRAffine
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.LowIRAffine.advance_sound, ``Strict.LowIRAffine.collect_sound,
                ``Strict.LowIRAffine.summarize_sound, ``Strict.LowIRAffine.same_scale_difference] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited four LowIR affine value theorems"
