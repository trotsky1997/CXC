-- SPDX-License-Identifier: Apache-2.0
import Strict.Counterexamples
import Strict.Parallel
import Strict.Protocol

namespace Strict.Examples

open Counterexamples

private def run (ops : List Op) (w : World := owned) : Bool :=
  (check ((ops.map (Cmd.step 0)).foldr .seq .skip) strict w).isSome

-- Loan slots, invalidation and independent roots.
example : run [.share 4, .share 9, .endShare 4, .via 9] = true := by decide
example : run [.share 4, .share 4] = false := by decide
example : run [.share 4, .edit 4] = false := by decide
example : run [.claim 7, .edit 8] = false := by decide
example : run [.claim 7, .read] = false := by decide
example : run [.claim 7, .edit 7, .endClaim 7, .read] = true := by decide
example : run [.share 4, .endShare 4, .resize 3, .via 4] = false := by decide
example : run [.share 4, .retire] = false := by decide
example : run [.consume, .store 1, .read] = true := by decide
example : run [.retire, .store 1] = false := by decide
example : run [.resize 0, .index 0 0] = false := by decide
example : run [.index 1 0] = false := by decide
example : check (.step 1 .read) strict owned = none := by decide
example : (check (.seq (.step 0 (.claim 0)) (.step 1 .read)) strict
    [.owned 1, .owned 1]).isSome = true := by decide

-- More than one possible loop-header state. An omitted state fails closure.
example : (check (.loop [empty, owned] (.step 0 (.store 1))) strict empty).isSome = true := by decide
example : check (.loop [empty] (.step 0 (.store 1))) strict empty = none := by decide
example : check (.seq (.loop [empty, owned] (.step 0 (.store 1))) (.step 0 .read))
    strict empty = none := by decide

private def start : Cmd := .step 0 .acquire
private def stop : Cmd := .step 0 .close
private def inspect : Cmd := .step 0 .read

def leak : Cmd := .seq start (.fork stop .skip)

/-- A leak policy adds a postcondition beyond the ordinary safety checks. -/
theorem leak_is_additional_policy :
    (check leak strict empty).isSome = true ∧
    Protocol.checkClosed 0 leak strict empty = false := by decide

example : Protocol.checkClosed 0 (.seq start (.seq (.loop [owned] inspect) stop))
    strict empty = true := by decide
example : Protocol.checkClosed 0 (.seq start (.seq stop stop)) strict empty = false := by decide
example : Protocol.checkClosed 0 (.seq start (.seq stop inspect)) strict empty = false := by decide
example : Protocol.checkClosed 0 (.seq start (.step 0 .retire)) strict empty = false := by decide
example : Protocol.checkClosed 0 (.seq start (.seq (.step 1 (.store 1)) stop))
    strict [{}, {}] = true := by decide

example : Parallel.compatible inspect inspect = true := by decide
example : Parallel.compatible inspect (.step 1 (.store 1)) = true := by decide
example : Parallel.compatible inspect (.fork .skip (.step 0 (.store 1))) = false := by decide
example : Parallel.compatible (.loop [owned] inspect) consume = false := by decide
example : Parallel.compatible .skip (.grant .ffi (.step 1 (.raw .ffi))) = false := by decide

end Strict.Examples
