-- SPDX-License-Identifier: Apache-2.0
import Strict.OptionalRefComposition
import Lean
open Lean Elab Command
run_cmd do
  let deps ← collectAxioms ``Strict.OptionalRef.two_calls_cover
  for dep in deps do
    unless #[``propext, ``Quot.sound].contains dep do
      throwError "unexpected dependency {dep} in Strict.OptionalRef.two_calls_cover"
  IO.println "Audited OptionalRef.two_calls_cover"
