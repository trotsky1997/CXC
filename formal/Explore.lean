-- SPDX-License-Identifier: Apache-2.0
import Strict.Counterexamples
import Strict.Range
import Strict.Effects
import Strict.Storage
import Strict.Transport
import Strict.Address
import Strict.OptionalRef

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

-- The IDs are observable only through equality. For each source family
-- and operator, enumerate both answers to all five evidence checks.
private def rangeChecks : IO Unit := do
  let origins : List Range.Origin := [.builtinArray, .initList, .stdArray, .custom]
  let ops : List Range.Operation :=
    [.dereference, .preincrement, .postincrement, .decrement, .offset, .arrow]
  let mut attempts := 0
  let mut approved := 0
  let mut weakOnly := 0
  for source in origins do
    for bits in List.range 32 do
      let operand := if bits.testBit 0 then 7 else 8
      let e : Range.Evidence := ⟨source, operand, 7, bits.testBit 1,
        bits.testBit 2, bits.testBit 3, bits.testBit 4⟩
      for op in ops do
        attempts := attempts + 1
        let cursorOp := op == .dereference || op == .preincrement
        let accepted := Range.allow e op
        if accepted != (bits == 31 && source != .custom && cursorOp) then
          throw (IO.userError s!"unexpected range decision {repr e} {repr op}")
        if accepted then approved := approved + 1
        if Range.weak e && cursorOp && !accepted then weakOnly := weakOnly + 1
  unless attempts == 768 && approved == 6 && weakOnly == 2 do
    throw (IO.userError "incomplete range coverage")
  IO.println s!"Range cursor approvals {approved}/{attempts}, weak-only approvals {weakOnly}"

-- The candidate runs cleanup only on fallthrough. Compare all exit
-- kinds, ordinary versus EH-only cleanup, throwing destructors and four
-- possible write summaries for the first two roots.
private def cleanupChecks : IO Unit := do
  let exits : List Effects.Exit := [.normal, .leaveLoop, .continueLoop, .returning, .raised]
  let summaries : List (List Effects.Root) := [[], [0], [1], [0,1]]
  let mut attempts := 0
  let mut weakOnly := 0
  for k in exits do
    for eh in [false, true] do
      for canThrow in [false, true] do
        for writes in summaries do
          attempts := attempts + 1
          let active := !eh || k == .raised
          let p := Effects.Program.scope (.exit k) writes eh canThrow
          let paths := Effects.analyze p Effects.checked
          let extra := active && canThrow && k != .raised
          unless paths.length == (if extra then 2 else 1) do
            throw (IO.userError "wrong cleanup exit count")
          for r in [0,1] do
            let keep := !(active && writes.contains r)
            let lease := Effects.Claim.lease 7
            let tag := Effects.Claim.tag true
            unless Effects.permits paths k r lease == keep &&
                Effects.permits paths k r tag == keep &&
                (!extra || Effects.permits paths .raised r lease == keep) do
              throw (IO.userError "wrong cleanup witness")
            if r == 0 && k != .normal && !keep then weakOnly := weakOnly + 1
  unless attempts == 80 && weakOnly == 20 do
    throw (IO.userError "incomplete cleanup coverage")
  IO.println s!"Fallthrough-only cleanup preserves stale facts in {weakOnly}/{attempts} cases"

-- Compare two candidate shortcuts to a typed storage summary. Ignoring
-- the second field loses possible owners. Dropping the full argument of
-- a storage promotion also drops its access checks.
private def storageChecks : IO Unit := do
  let roots : List (Storage.Origin × Bool) := [(.fixed,true), (.caller,true),
    (.owned 0,false), (.temporary 0,false)]
  let mut skippedFields := 0
  let mut skippedChecks := 0
  for (a, safeA) in roots do
    for (b, safeB) in roots do
      let p := Storage.Expr.fields (.root a) (.root b)
      let actual := Storage.permit (Storage.analyze p [.caller])
      let weak := Storage.permit (Storage.firstOnly p [.caller])
      unless actual == (safeA && safeB) && weak == safeA do
        throw (IO.userError "incorrect aggregate projection")
      if weak && !actual then skippedFields := skippedFields + 1
    for grant in [true, false] do
      let p := Storage.Expr.promote (.access grant .current)
      let actual := Storage.permit (Storage.analyze p [a])
      unless actual == grant do
        throw (IO.userError "incorrect access through static promotion")
      let weak := Storage.permit (Storage.analyze (.root .fixed) [a])
      if weak && !actual then skippedChecks := skippedChecks + 1
  unless skippedFields == 4 && skippedChecks == 4 do
    throw (IO.userError "incomplete storage coverage")
  IO.println s!"Ignoring a field misses {skippedFields}/16, skipping promotion input misses {skippedChecks}/8"

-- Compare a snapshot with the incorrect rule that consults its source
-- at send time. Include both separate capture fields and replacement.
private def transferChecks : IO Unit := do
  let mut attempts := 0
  let mut badApprovals := 0
  let mut unnecessary := 0
  for old in List.range 4 do
    for captured in List.range 4 do
      for replacement in List.range 4 do
        for attach in [false, true] do
          attempts := attempts + 1
          let initial : Transport.Bounds := fun i => if i == 0 then captured else old
          let next := if replacement == 0 then Transport.Payload.owned else .loan (replacement - 1)
          let p := Transport.Program.seq (.save 1 attach (.copy 0)) (.save 0 false next)
          let b := Transport.analyze p initial
          let correct := Transport.allow (b 1) (.task false)
          let weak := Transport.allow (b 0) (.task false)
          let expected := if attach then max old captured else captured
          unless b 1 == expected && b 0 == replacement &&
              correct == (expected == 0) && Transport.allow (b 1) (.task true) &&
              Transport.allow (b 1) .caller == correct do
            throw (IO.userError "incorrect callback snapshot")
          if weak && !correct then badApprovals := badApprovals + 1
          if correct && !weak then unnecessary := unnecessary + 1
  unless attempts == 128 && badApprovals == 27 && unnecessary == 15 do
    throw (IO.userError "incomplete callback coverage")
  IO.println s!"Late source lookup makes {badApprovals} unsafe approvals and {unnecessary} false rejections in {attempts} cases"

-- Compare the guarded rule to a shortcut treating weak declarations as
-- always present. A missing target suffices to refute that shortcut.
private def addressChecks : IO Unit := do
  let operands : List Address.Operand := [.null, .strong 2, .weak 2, .unknown 2, .failed]
  let assumePresent : Address.Operand → Address.Operand
    | .weak k => .strong k
    | x => x
  let missing : Address.World := ⟨id, fun _ => none, fun _ => .null⟩
  let found : Address.World := ⟨id, some, .location⟩
  let mut attempts := 0
  let mut approved := 0
  let mut unsound := 0
  for bits in List.range 16 do
    let s : Address.Site := ⟨bits.testBit 0, bits.testBit 1, bits.testBit 2, bits.testBit 3⟩
    for a in operands do
      for b in operands do
        for eq in [true, false] do
          attempts := attempts + 1
          if let some out := Address.fold s eq a b then
            unless bits == 15 && Address.compareAt missing eq a b == some out &&
                Address.compareAt found eq a b == some out do
              throw (IO.userError "unsound constant address comparison")
            approved := approved + 1
          if let some out := Address.fold s eq (assumePresent a) (assumePresent b) then
            if Address.compareAt missing eq a b != some out then unsound := unsound + 1
  unless attempts == 800 && approved == 4 && unsound == 4 do
    throw (IO.userError "incomplete constant address coverage")
  IO.println s!"Constant addresses fold in {approved}/{attempts} cases, assuming weak presence misfolds {unsound}"

-- Keeping the constructor-time origin after rebinding is incorrect.
-- Include disengagement, exchange's previous value and an optional join.
private def optionalChecks : IO Unit := do
  let roots : List (Option OptionalRef.Owner) := [none, some OptionalRef.outside, some OptionalRef.inside]
  let mut total := 0
  let mut missed := 0
  let mut rejected := 0
  for a in roots do
    for b in roots do
      let h : OptionalRef.Summary := fun i => [(if i == 0 then a else b).map OptionalRef.Owner.depth]
      let cases : List (OptionalRef.Program × List (Option OptionalRef.Owner) ×
          List (Option OptionalRef.Owner) × Option OptionalRef.Owner) := [
        (.set 0 b, [b], [b], b),
        (.set 0 none, [none], [b], b),
        (.swap 0 1, [b], [a], b),
        (.copy 1 0, [a], [a], a),
        (OptionalRef.exchange 1 0 b, [b], [a], a),
        (.choice .skip (.set 0 b), [a,b], [b,b], b),
        (.choice (.set 0 none) (.set 0 b), [none,b], [b,b], b),
        (.seq (.copy 1 0) (.set 0 b), [b], [a], a)]
      for (p, u, v, previous) in cases do
        for (slot, expected, old) in [(0,u,a), (1,v,previous)] do
          let summary := OptionalRef.analyze p h slot
          let pass := OptionalRef.mayStore 0 summary
          unless summary == expected.map (·.map OptionalRef.Owner.depth) &&
              pass == !expected.contains (some OptionalRef.inside) &&
              OptionalRef.mayRead summary == !expected.contains none do
            throw (IO.userError s!"incorrect optional reference state {repr p} {slot} {repr summary}")
          total := total + 1
          let weak := old != some OptionalRef.inside
          if pass && !weak then rejected := rejected + 1
          if !pass && weak then missed := missed + 1
  unless total == 144 && missed == 14 && rejected == 15 do
    throw (IO.userError "incomplete optional coverage")
  IO.println s!"Stale optional bindings make {missed} unsafe approvals and {rejected} false rejections in {total} cases"

def main : IO Unit := do
  optionalChecks
  addressChecks
  transferChecks
  storageChecks
  cleanupChecks
  rangeChecks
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
