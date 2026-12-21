-- SPDX-License-Identifier: Apache-2.0
import Strict.Counterexamples

/-!
Bounded search over candidate rules. Report concrete test counts separately
from the unbounded path theorems proved in Strict.Counterexamples.
-/
open Strict Strict.Counterexamples

private def alphabet : List (String × Cmd) := [
  ("skip", .skip), ("initialize", .step 0 (.store 1)), ("read", .step 0 .read),
  ("consume", .step 0 .consume), ("retire", .step 0 .retire),
  ("share", .step 0 (.share 0)), ("claim", .step 0 (.claim 0)),
  ("read-reference", .step 0 (.via 0)), ("edit-reference", .step 0 (.edit 0)),
  ("end-shared", .step 0 (.endShare 0)), ("end-exclusive", .step 0 (.endClaim 0)),
  ("clear", .step 0 (.resize 0)), ("index-zero", .step 0 (.index 0 0))]

private def initial : List (String × World) :=
  [("empty", empty), ("live", owned), ("zero-size", [.owned 0])]

def main : IO Unit := do
  let mut joins := 0
  let mut loops := 0
  let mut joinTests := 0
  let mut loopTests := 0
  for (state, w) in initial do
    for (left, a) in alphabet do
      for (right, b) in alphabet do
        loopTests := loopTests + 1
        let body := Cmd.seq a b
        if (check body strict w).isSome && (check (.seq body body) strict w).isNone then
          let some out := check body strict w | throw (IO.userError "inconsistent first iteration")
          if (check (.loop (w :: out) body) strict w).isSome then
            throw (IO.userError "loop certificate admitted an unsafe second iteration")
          if loops = 0 then
            IO.println s!"Loop witness from {state} repeats [{left}, {right}]"
          loops := loops + 1
        let fork := Cmd.fork a b
        for (next, c) in alphabet do
          joinTests := joinTests + 1
          let some states := check fork strict w | continue
          let permissive := states.any fun s => (check c strict s).isSome
          if permissive && (check (.seq fork c) strict w).isNone then
            if joins = 0 then
              IO.println s!"Join witness from {state} takes [{left}] or [{right}], then [{next}]"
            joins := joins + 1
  unless joins > 0 && loops > 0 do throw (IO.userError "no candidate-rule witnesses found")
  IO.println s!"Weak joins differ on {joins}/{joinTests}, weak loops on {loops}/{loopTests}"
