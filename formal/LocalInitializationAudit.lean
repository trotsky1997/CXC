-- SPDX-License-Identifier: Apache-2.0
import Strict.LocalInitialization
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.other_store_cannot_initialize, ``Strict.same_store_initializes] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited two local initialization theorems"
