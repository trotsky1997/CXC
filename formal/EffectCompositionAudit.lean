-- SPDX-License-Identifier: Apache-2.0
import Strict.EffectComposition
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.Effects.frame_compose, ``Strict.Effects.revoke_compose,
                ``Strict.Effects.sequential_frame_valid] do
    let deps ← collectAxioms decl
    for dep in deps do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited three effect composition theorems"
