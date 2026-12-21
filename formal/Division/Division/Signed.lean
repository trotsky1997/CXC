-- SPDX-License-Identifier: Apache-2.0
import Division.Unsigned

/-! Two's-complement encodings and truncated signed division.
The exceptional signed quotient traps even for the remainder-only entry. -/
namespace Division

def signedFit (z : Int) : Prop := -(signBit : Int) ≤ z ∧ z < signBit

def encode (z : Int) : Nat := if z < 0 then limit - z.natAbs else z.natAbs

def decode (u : Nat) : Int := if u < signBit then u else (u : Int) - limit

def negateWord (u : Nat) : Nat := if u = 0 then 0 else limit - u

def magnitude (z : Int) : Nat := if z < 0 then negateWord (encode z) else encode z

def negativeQuotient (a b : Int) : Bool := decide (a < 0) != decide (b < 0)

def applySign (neg : Bool) (u : Nat) : Int :=
  decode (if neg then negateWord u else u)

def signs (a b : Int) (p : Nat × Nat) : Int × Int :=
  (applySign (negativeQuotient a b) p.1, applySign (decide (a < 0)) p.2)

def signedRun (a b : Int) : Option (Int × Int) :=
  if encode a = signBit ∧ b = -1 then none
  else (run (magnitude a) (magnitude b)).map (signs a b)

def signedRef (a b : Int) : Option (Int × Int) :=
  if b = 0 ∨ (a = -(signBit : Int) ∧ b = -1) then none else some (a.tdiv b, a.tmod b)

private theorem twice : limit = 2 * signBit := by decide

theorem magnitude_exact {z : Int} (h : signedFit z) :
    magnitude z = z.natAbs ∧ magnitude z < limit ∧
    (encode z = signBit ↔ z = -(signBit : Int)) := by
  have := twice
  unfold signedFit at h
  by_cases neg : z < 0
  · have nz : limit - z.natAbs ≠ 0 := by omega
    simp only [magnitude, encode, negateWord, if_pos neg, if_neg nz]
    refine ⟨by omega, by omega, ⟨?_, ?_⟩⟩ <;> intro h <;> omega
  · simp only [magnitude, encode, if_neg neg]
    refine ⟨trivial, by omega, ⟨?_, ?_⟩⟩ <;> intro h <;> omega

def signedNumber (neg : Bool) (n : Nat) : Int := if neg then -(n : Int) else n

theorem sign_exact {neg : Bool} {n : Nat} (fit : signedFit (signedNumber neg n)) :
    applySign neg n = signedNumber neg n := by
  have := twice
  unfold signedFit signedNumber at fit
  unfold applySign signedNumber
  cases neg <;> simp only [Bool.false_eq_true, ↓reduceIte, negateWord, decode] at *
    <;> split <;> (try split) <;> omega

theorem signed_values (a b : Int) :
    signedNumber (negativeQuotient a b) (a.natAbs / b.natAbs) = a.tdiv b ∧
    signedNumber (decide (a < 0)) (a.natAbs % b.natAbs) = a.tmod b := by
  have nat : ∀ m, (Int.ofNat m).natAbs = m := fun _ => rfl
  cases a <;> cases b <;>
    simp only [nat, Int.natAbs_negSucc] <;>
    simp only [signedNumber, negativeQuotient, Int.negSucc_eq, Int.neg_tdiv, Int.tdiv_neg,
      Int.neg_tmod, Int.tmod_neg, Int.neg_neg, Int.ofNat_tdiv, Int.ofNat_tmod] <;>
    simp [Int.not_lt.mpr (Int.natCast_nonneg _)]

theorem representable {a b : Int} (ha : signedFit a) (hb : signedFit b)
    (nz : b ≠ 0) (normal : ¬(a = -(signBit : Int) ∧ b = -1)) :
    signedFit (a.tdiv b) ∧ signedFit (a.tmod b) := by
  unfold signedFit at *
  have pos := Int.natAbs_pos.mpr nz
  have q := Nat.div_le_self a.natAbs b.natAbs
  have r := Nat.mod_lt a.natAbs pos
  have absQ : (a.tdiv b).natAbs = a.natAbs / b.natAbs := Int.natAbs_tdiv ..
  rw [← absQ] at q
  rw [← Int.natAbs_tmod] at r
  refine ⟨⟨by omega, ?_⟩, by omega, by omega⟩
  by_cases wide : 2 ≤ b.natAbs
  · have lt := Nat.lt_of_lt_of_le (show a.natAbs < signBit * 2 by omega)
        (Nat.mul_le_mul_left signBit wide)
    have small := (Nat.div_lt_iff_lt_mul pos).mpr lt
    rw [← absQ] at small
    omega
  · have unit : b = 1 ∨ b = -1 := by omega
    rcases unit with rfl | rfl
    · simpa using ha.2
    · simp only [Int.tdiv_neg, Int.tdiv_one]
      have except : a ≠ -(signBit : Int) := fun h => normal ⟨h, rfl⟩
      clear normal
      omega

theorem signed_exact {a b : Int} (ha : signedFit a) (hb : signedFit b) :
    signedRun a b = signedRef a b := by
  obtain ⟨ma, fa, exceptional⟩ := magnitude_exact ha
  obtain ⟨mb, fb, _⟩ := magnitude_exact hb
  unfold signedRun signedRef
  simp only [exceptional]
  split
  · rename_i overflow
    rw [if_pos (Or.inr overflow)]
  rename_i normal
  rw [(unsigned_exact fa fb).2, ma, mb, reference]
  by_cases zero : b = 0
  · simp [zero]
  have nz := Nat.ne_of_gt (Int.natAbs_pos.mpr zero)
  rw [if_neg nz, if_neg (not_or_intro zero normal), Option.map_some]
  obtain ⟨fq, fr⟩ := representable ha hb zero normal
  obtain ⟨q, r⟩ := signed_values a b
  unfold signs
  dsimp
  rw [sign_exact (q.symm ▸ fq), sign_exact (r.symm ▸ fr), q, r]

end Division
