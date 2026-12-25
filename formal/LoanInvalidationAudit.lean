-- SPDX-License-Identifier: Apache-2.0
import Strict.LoanInvalidation
import Lean
open Lean Elab Command

run_cmd do
  for decl in #[``Strict.end_one_share_retains_other, ``Strict.end_last_share_allows_resize] do
    for dep in (← collectAxioms decl) do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println "Audited two shared-loan invalidation theorems"
