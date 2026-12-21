-- SPDX-License-Identifier: Apache-2.0
import Division.Cost
import Division.Signed

namespace Division

/-- An invalid rewrite that also uses 64-bit numerators for 33-bit divisors.
Only the low append wraps on the example below. -/
def tooWide (a b : Nat) : Nat × Nat :=
  let m := middle a b
  let x := ((m.x % b) * radix + a % radix) % word
  (m.q * radix + x / b, x % b)

theorem chunk_counterexample :
    tooWide word (radix + 1) = (0, 0) ∧
    reference word (radix + 1) = some (radix - 1, 1) ∧
    choose word (radix + 1) = .binary := by decide

theorem repaired :
    run word (radix + 1) = some (radix - 1, 1) :=
  (unsigned_exact (by decide) (by decide)).2.trans chunk_counterexample.2.1

/-- A mask on a *signed* input would give the wrong remainder. -/
theorem sign_counterexample :
    encode (-(2^80 + 7)) &&& 3 = 1 ∧
    signedRef (-(2^80 + 7)) 4 = some (-(2^78 + 1), -3) := by decide

set_option maxRecDepth 2048 in
theorem extremes :
    oldCost (limit - 1) 1 = 255 ∧ cost (limit - 1) 1 = 0 ∧
    cost (limit - 1) (radix + 1) = 96 := by decide

example : signedRun (-(signBit : Int)) (-1) = none := by decide
example : signedRun (-(signBit : Int)) 1 = some (-(signBit : Int), 0) := by decide
example : run (limit - 1) signBit = some (1, signBit - 1) := by decide
example : run 0 0 = none := by decide

end Division
