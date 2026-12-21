-- SPDX-License-Identifier: Apache-2.0
import Std

/-! Unsigned long division on the 128-bit CXC runtime targets.
The machine below tracks the actual partial quotient, residual, shifted
divisor and countdown. Its specification uses independent Euclidean division.
All boundedness arguments use natural numbers before truncation. -/
namespace Division

abbrev limit : Nat := 2 ^ 128
abbrev word : Nat := 2 ^ 64
abbrev radix : Nat := 2 ^ 32
abbrev signBit : Nat := 2 ^ 127

theorem unique {a b q r : Nat} (pos : 0 < b)
    (eq : r + b * q = a) (lt : r < b) :
    (q, r) = (a / b, a % b) := by
  obtain ⟨hq, hr⟩ := (Nat.div_mod_unique pos).mpr ⟨eq, lt⟩
  rw [hq, hr]

structure Cursor where
  q : Nat
  r : Nat
  d : Nat
  deriving Repr, DecidableEq

def advance (s : Cursor) : Cursor :=
  if s.d ≤ s.r then ⟨s.q * 2 + 1, s.r - s.d, s.d / 2⟩
  else ⟨s.q * 2, s.r, s.d / 2⟩

def sweep : Nat → Cursor → Nat × Nat
  | 0, s => (s.q, s.r)
  | n + 1, s => sweep n (advance s)

def fits (s : Cursor) : Prop := s.q < limit ∧ s.r < limit ∧ s.d < limit

inductive Bounded : Nat → Cursor → Prop where
  | stop {s} : fits s → Bounded 0 s
  | go {n s} : fits s → Bounded n (advance s) → Bounded (n + 1) s

/-- With n bits left, the value represented by q is scaled by 2^n.
The terminal residual is strictly less than the original divisor.
The quotient and residual fit after each step, including each increment. -/
theorem sweep_exact {a b : Nat} (ha : a < limit) (hb : 0 < b)
    (n q r : Nat) (value : r + b * 2 ^ n * q = a) (small : r < b * 2 ^ n)
    (trial : b * 2 ^ n / 2 < limit) :
    sweep n ⟨q, r, b * 2 ^ n / 2⟩ = (a / b, a % b) ∧
    Bounded n ⟨q, r, b * 2 ^ n / 2⟩ := by
  have initial (n q r : Nat) (h : r + b * 2 ^ n * q = a)
      (t : b * 2 ^ n / 2 < limit) : fits ⟨q, r, b * 2 ^ n / 2⟩ := by
    have le := Nat.le_mul_of_pos_left q (Nat.mul_pos hb (Nat.pow_pos (by decide : 0 < 2) (n := n)))
    exact ⟨by dsimp; omega, by dsimp; omega, t⟩
  induction n generalizing q r with
  | zero =>
    have init := initial 0 q r value trial
    simp only [Nat.pow_zero, Nat.mul_one] at value small
    exact ⟨unique hb value small, .stop init⟩
  | succ n ih =>
    have init := initial (n + 1) q r value trial
    rw [Nat.pow_succ, ← Nat.mul_assoc b, Nat.mul_div_cancel _ (by decide : 0 < 2)] at trial init ⊢
    rw [Nat.pow_succ, ← Nat.mul_assoc b] at value small
    have next : b * 2 ^ n / 2 < limit := by omega
    rw [Nat.mul_assoc, Nat.mul_comm 2 q] at value
    simp only [sweep]
    suffices step : sweep n (advance ⟨q, r, b * 2 ^ n⟩) = (a / b, a % b) ∧
        Bounded n (advance ⟨q, r, b * 2 ^ n⟩) from
      ⟨step.1, .go init step.2⟩
    unfold advance
    dsimp
    split
    · apply ih
      · rw [Nat.mul_add, Nat.mul_one]
        omega
      · omega
      · exact next
    · exact ih _ _ value (by omega) next

/-- The leading-zero count has a defined meaning only on nonzero input. -/
def leading (a : Nat) : Nat := 127 - a.log2

def gap (a b : Nat) : Nat := leading b - leading a

theorem align {a b : Nat} (ha : a < limit) (hb : 0 < b) (ba : b ≤ a) :
    gap a b < 128 ∧ b.log2 + gap a b = a.log2 ∧
    b * 2 ^ gap a b < limit ∧ a < b * 2 ^ (gap a b + 1) := by
  have an : a ≠ 0 := by omega
  have bn : b ≠ 0 := by omega
  have abit := (Nat.log2_lt an).mpr ha
  have le := (Nat.le_log2 an).mpr (Nat.le_trans (Nat.log2_self_le bn) ba)
  have bits : b.log2 + gap a b = a.log2 := by unfold gap leading; omega
  refine ⟨by omega, bits, ?_, ?_⟩
  · have upper := Nat.mul_lt_mul_of_pos_right (Nat.lt_log2_self (n := b))
        (Nat.pow_pos (by decide : 0 < 2) (n := gap a b))
    rw [← Nat.pow_add, Nat.add_right_comm, bits] at upper
    exact Nat.lt_of_lt_of_le upper (Nat.pow_le_pow_right (by decide) abit)
  · have lower := Nat.mul_le_mul_right (2 ^ (gap a b + 1)) (Nat.log2_self_le bn)
    rw [← Nat.pow_add, ← Nat.add_assoc, bits] at lower
    exact Nat.lt_of_lt_of_le Nat.lt_log2_self lower

def general (a b : Nat) : Nat × Nat :=
  sweep (gap a b + 1) ⟨0, a, b <<< gap a b⟩

theorem general_exact {a b : Nat} (ha : a < limit) (hb : 0 < b) (ba : b ≤ a) :
    general a b = (a / b, a % b) ∧
    Bounded (gap a b + 1) ⟨0, a, b <<< gap a b⟩ := by
  obtain ⟨_, _, bound, small⟩ := align ha hb ba
  have eq : b * 2 ^ (gap a b + 1) / 2 = b * 2 ^ gap a b := by
    rw [Nat.pow_succ, ← Nat.mul_assoc, Nat.mul_div_cancel _ (by decide)]
  have res := sweep_exact ha hb (gap a b + 1) 0 a (by simp) small (by rwa [eq])
  rw [eq] at res
  simpa only [general, Nat.shiftLeft_eq] using res

end Division
