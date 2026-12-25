-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
Bit-vector value contract for the possible-bits AND simplifications.
The LowIR integer Lean emitter models ordinary bitwise AND on BitVec.
The optimizer must separately establish that the mask of possible bits
covers all actual bits of the SSA value. No IR validation, poison,
effect preservation, pointer or machine-code semantics are modeled here.
-/
namespace Strict.LowIRMask

abbrev covers {w : Nat} (value possible : BitVec w) : Prop :=
  value &&& ~~~possible = 0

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

private theorem complement_bit {w : Nat} (value : BitVec w) {i : Nat}
    (hi : i < w) : (~~~value)[i] = !value[i] := by
  have ones : (BitVec.allOnes w)[i] = true := by
    rw [BitVec.getElem_eq_testBit_toNat, BitVec.toNat_allOnes, mask_bit, decide_eq_true hi]
  rw [BitVec.not_def, BitVec.getElem_xor, ones]
  cases value[i] <;> rfl

theorem keep_mask {w : Nat} {value possible mask : BitVec w}
    (cover : covers value possible) (keep : possible &&& ~~~mask = 0) :
    value &&& mask = value := by
  ext i hi
  have a := BitVec.eq_of_getElem_eq_iff.mp cover i hi
  have b := BitVec.eq_of_getElem_eq_iff.mp keep i hi
  simp only [BitVec.getElem_and, complement_bit] at a b ⊢
  cases hv : value[i] <;> cases hp : possible[i] <;> cases hm : mask[i] <;> simp_all

theorem clear_mask {w : Nat} {value possible mask : BitVec w}
    (cover : covers value possible) (clear : possible &&& mask = 0) :
    value &&& mask = 0 := by
  ext i hi
  have a := BitVec.eq_of_getElem_eq_iff.mp cover i hi
  have b := BitVec.eq_of_getElem_eq_iff.mp clear i hi
  simp only [BitVec.getElem_and, complement_bit] at a b ⊢
  cases hv : value[i] <;> cases hp : possible[i] <;> cases hm : mask[i] <;> simp_all

end Strict.LowIRMask
