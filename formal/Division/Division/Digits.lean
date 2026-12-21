-- SPDX-License-Identifier: Apache-2.0
import Division.Kernel

/-! Base 2^32 extraction with one 64-bit leading block and two 32-bit digits.
The input and accumulated quotient have 128 bits. Each division and remainder
uses an unsigned 64-bit numerator and divisor on the target. -/
namespace Division

structure Chunk where
  q : Nat
  x : Nat
  deriving DecidableEq, Repr

def append (b : Nat) (s : Chunk) (digit : Nat) : Chunk :=
  let x := (s.x % b) * radix + digit
  ⟨s.q * radix + x / b, x⟩

def first (a b : Nat) : Chunk := ⟨a / word / b, a / word⟩

def middle (a b : Nat) : Chunk := append b (first a b) (a / radix % radix)

def last (a b : Nat) : Chunk := append b (middle a b) (a % radix)

def digits (a b : Nat) : Nat × Nat := ((last a b).q, (last a b).x % b)

def safeChunk (b : Nat) (s : Chunk) : Prop :=
  s.x < word ∧ s.x / b < radix ∧ s.q < limit

theorem append_exact {a b digit : Nat} {s : Chunk} (hb : 0 < b) (small : b < radix)
    (d : digit < radix) (h : s.x % b + b * s.q = a) (fit : a * radix + digit < limit) :
    (append b s digit).x % b + b * (append b s digit).q = a * radix + digit ∧
    safeChunk b (append b s digit) := by
  have scale := Nat.mul_le_mul_right radix (Nat.mod_lt s.x hb)
  rw [Nat.succ_mul] at scale
  have lt : s.x % b * radix + digit < b * radix :=
    Nat.lt_of_lt_of_le (Nat.add_lt_add_left d _) scale
  have eq : (append b s digit).x % b + b * (append b s digit).q = a * radix + digit := by
    simp only [append, Nat.mul_add, ← Nat.mul_assoc]
    rw [← h, Nat.add_mul]
    rw [Nat.add_left_comm, Nat.mod_add_div]
    ac_rfl
  refine ⟨eq, ?_, ?_, ?_⟩
  · exact Nat.lt_trans lt (Nat.mul_lt_mul_of_pos_right small (by decide : 0 < radix))
  · apply (Nat.div_lt_iff_lt_mul hb).mpr
    rwa [Nat.mul_comm radix b]
  · have le := Nat.le_mul_of_pos_left (append b s digit).q hb
    rw [← eq] at fit
    exact Nat.lt_of_le_of_lt (Nat.le_trans le (Nat.le_add_left ..)) fit

/-- The first numerator fits a machine word. Both successive numerators
fit a word and their quotient digits fit 32 bits. No left shift loses data. -/
theorem digits_exact {a b : Nat} (ha : a < limit) (hb : 0 < b) (small : b < radix) :
    digits a b = (a / b, a % b) ∧
    (first a b).x < word ∧ safeChunk b (middle a b) ∧ safeChunk b (last a b) := by
  have top : a / word < word := (Nat.div_lt_iff_lt_mul (by decide : 0 < word)).mpr ha
  have m : a / word * radix + a / radix % radix = a / radix := by
    have eq := Nat.div_add_mod' (a / radix) radix
    rw [Nat.div_div_eq_div_mul] at eq
    exact eq
  have l := Nat.div_add_mod' a radix
  have hi := Nat.mod_add_div (a / word) b
  obtain ⟨meq, msafe⟩ := append_exact (s := first a b) hb small
    (Nat.mod_lt (a / radix) (by decide : 0 < radix)) hi
    (by rw [m]; exact Nat.lt_of_le_of_lt (Nat.div_le_self ..) ha)
  rw [m] at meq
  obtain ⟨leq, lsafe⟩ := append_exact (s := middle a b) hb small
    (Nat.mod_lt a (by decide : 0 < radix)) meq (by rwa [l])
  rw [l] at leq
  exact ⟨unique hb leq (Nat.mod_lt _ hb), top, msafe, lsafe⟩

end Division
