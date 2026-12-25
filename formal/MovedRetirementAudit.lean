-- SPDX-License-Identifier: Apache-2.0
import Strict.MovedRetirement
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.moved_owner_can_retire, ``Strict.moved_owner_cannot_protocol_close,
                ``Strict.moved_retirement_no_reopen] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited three moved-owner retirement theorems"
