-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
Value-only conditions of unsign_tested_division in integer_patterns.cpp.
The concrete signed numerator and positive power-of-two divisor are
premises; the recognition of dominating tests is not modeled.
-/
namespace Strict.LowIRTestedDivision

theorem divide_nonnegative {w k : Nat} (x divisor : BitVec w)
    (nonnegative : x.msb = false) (positiveSign : divisor.msb = false)
    (power : divisor.toNat = 2 ^ k) :
    x.sdiv divisor = x >>> k := by
  rw [BitVec.sdiv_eq, nonnegative, positiveSign]
  apply BitVec.eq_of_toNat_eq
  change (x / divisor).toNat = (x >>> k).toNat
  rw [BitVec.toNat_udiv, BitVec.toNat_ushiftRight, power, Nat.shiftRight_eq_div_pow]

-- The standard all-ones per-bit lemma currently has a Classical.choice
-- dependency. Reuse the constructive mask-bit induction pattern from
-- Division.Unsigned instead of broadening this project's axiom policy.
private theorem mask_bit (k i : Nat) :
    (2 ^ k - 1 : Nat).testBit i = decide (i < k) := by
  induction k generalizing i with
  | zero => simp
  | succ k ih =>
    have pos := Nat.pow_pos (by decide : 0 < 2) (n := k)
    cases i with
    | zero =>
      rw [Nat.testBit_zero, Nat.pow_succ, decide_eq_true (Nat.succ_pos k)]
      exact decide_eq_true (by omega)
    | succ i =>
      rw [Nat.testBit_succ, Nat.pow_succ, show (2 ^ k * 2 - 1) / 2 = 2 ^ k - 1 by omega, ih]
      simp

private theorem mask_mod (a k : Nat) : a &&& (2 ^ k - 1) = a % 2 ^ k := by
  apply Nat.eq_of_testBit_eq
  intro i
  rw [Nat.testBit_and, Nat.testBit_mod_two_pow, mask_bit, Bool.and_comm]

theorem remainder_nonnegative {w k : Nat} (x divisor : BitVec w)
    (nonnegative : x.msb = false) (positiveSign : divisor.msb = false)
    (power : divisor.toNat = 2 ^ k) :
    x.srem divisor = x &&& BitVec.ofNat w (2 ^ k - 1) := by
  rw [BitVec.srem_eq, nonnegative, positiveSign]
  apply BitVec.eq_of_toNat_eq
  change (x % divisor).toNat = (x &&& BitVec.ofNat w (2 ^ k - 1)).toNat
  have fit : 2 ^ k < 2 ^ w := power ▸ divisor.isLt
  have maskFit : 2 ^ k - 1 < 2 ^ w :=
    Nat.lt_of_le_of_lt (Nat.sub_le _ _) fit
  rw [BitVec.toNat_umod, BitVec.toNat_and, BitVec.toNat_ofNat, Nat.mod_eq_of_lt maskFit,
    power, mask_mod]

end Strict.LowIRTestedDivision
