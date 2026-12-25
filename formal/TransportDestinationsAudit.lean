-- SPDX-License-Identifier: Apache-2.0
import Strict.TransportDestinations
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.Transport.allow_max, ``Strict.Transport.choose_destination,
                ``Strict.Transport.bundle_destination, ``Strict.Transport.branch_destination] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited four transport destination theorems"
